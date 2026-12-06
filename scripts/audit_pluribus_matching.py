#!/usr/bin/env python3
"""Exploratory held-out reference coverage; no optimal-play inference."""
import collections as C
import itertools as I
import json
import math
import random
import re
import sqlite3
import time
import zlib
from pathlib import Path
from audit_pluribus_full import DB, hand_class, RANK, need

REPORT=Path("pluribus-matching-report.json")
SEED=20261206
STREETS=("preflop","flop","turn","river")
SUITS="cdhs"
SIZES=(0.0,0.10,0.25,0.50,None)
LEVELS=("exact_cards","features")
N_QUERY=500
RANKS={r:i+2 for i,r in enumerate(RANK)}
STRAIGHTS=[frozenset(range(i,i+5)) for i in range(2,11)]+[frozenset((14,2,3,4,5))]

def rank5(cards):
    ranks=[RANKS[c[0]] for c in cards]
    counts=C.Counter(ranks)
    groups=sorted(((v,k) for k,v in counts.items()),reverse=True)
    flush=len({c[1] for c in cards})==1
    straight=max((5 if 14 in s and 2 in s else max(s) for s in STRAIGHTS if s<=set(ranks)),default=0)
    if flush and straight:return (8,straight)
    if groups[0][0]==4:return (7,groups[0][1],groups[1][1])
    if groups[0][0]==3 and groups[1][0]==2:return (6,groups[0][1],groups[1][1])
    if flush:return (5,*sorted(ranks,reverse=True))
    if straight:return (4,straight)
    if groups[0][0]==3:return (3,groups[0][1],*sorted((k for v,k in groups[1:]),reverse=True))
    if groups[0][0]==2 and groups[1][0]==2:return (2,max(groups[0][1],groups[1][1]),min(groups[0][1],groups[1][1]),groups[2][1])
    if groups[0][0]==2:return (1,groups[0][1],*sorted((k for v,k in groups[1:]),reverse=True))
    return (0,*sorted(ranks,reverse=True))

def canonical(hole,board):
    # Suit-isomorphism; preserve turn/river order, not flop or hole ordering.
    best=None
    for perm in I.permutations(SUITS):
        m=dict(zip(SUITS,perm))
        tr=lambda c:c[0]+m[c[1]]
        candidate=(tuple(sorted(map(tr,hole))),tuple(sorted(map(tr,board[:3]))),tuple(map(tr,board[3:])))
        if best is None or candidate<best:best=candidate
    return best

def features(hole,board):
    # Rank-aware but intentionally coarse; not an equity estimator.
    hr=[RANKS[c[0]] for c in hole]; br=[RANKS[c[0]] for c in board]
    allc=hole+board
    best=max(rank5(x) for x in I.combinations(allc,5))
    boardbest=rank5(board) if len(board)==5 else None
    hset=set(hr); bset=set(br); aset=hset|bset
    # Number of distinct missing ranks completing a five-rank straight with
    # at least one rank supplied only by hole cards. Not clean-out count.
    draws=0
    if len(board)<5 and best[0]<4:
        outs={next(iter(s-aset)) for s in STRAIGHTS if len(s-aset)==1 and (s&hset)-bset}
        draws=len(outs)
    suit_counts=C.Counter(c[1] for c in allc)
    bs=C.Counter(c[1] for c in board)
    hs=C.Counter(c[1] for c in hole)
    fd=tuple(sorted((bs[s],hs[s]) for s in SUITS if len(board)<5 and suit_counts[s]==4 and hs[s]>0))
    backdoor=tuple(sorted((bs[s],hs[s]) for s in SUITS if len(board)==3 and suit_counts[s]==3 and hs[s]>0))
    nut_blockers=tuple(sorted(bs[s] for s in SUITS if bs[s]>=3 and
        next((r+s for r in reversed(RANK) if r+s not in board),None) in hole))
    board_pairs=tuple(sorted(C.Counter(br).values(),reverse=True))
    board_suits=tuple(sorted(bs.values(),reverse=True))
    board_straight_pressure=max(len(s&bset) for s in STRAIGHTS)
    # Pair relation and overcards retain relative rather than absolute board rank.
    match_ranks=tuple(sorted((sorted(bset,reverse=True).index(r) for r in hset&bset)))
    pocket_relation=(sum(r>hr[0] for r in br) if hr[0]==hr[1] else -1)
    overcards=sum(r>max(br) for r in hr)
    return (best[0],boardbest is not None and best==boardbest,match_ranks,pocket_relation,
        overcards,draws,fd,backdoor,nut_blockers,board_pairs,board_suits,board_straight_pressure)

def context(d,level):
    prefix=d["public_prefix"]
    shape=tuple(("board",len(x[1])) if x[0]=="board" else (x[0],x[1]) for x in prefix)
    before_flop=list(I.takewhile(lambda x:x[0]!="board",prefix))
    raises=sum(x[1] in ("raise","bet") for x in before_flop)
    pot_type=("unraised","single_raised","three_bet","four_bet_plus")[min(3,raises)]
    opp=sorted(d["opponents"],key=lambda x:x["position"])
    key=(d["street"],d["position"],d["active_count"],tuple(x["position"] for x in opp),pot_type,shape,d["call_bb"]>0)
    if d["street"]=="preflop": key+=(hand_class(d["hole"]),)
    elif level=="exact_cards":key+=canonical(d["hole"],d["board"])
    else:key+=(features(d["hole"],d["board"]),)
    # Compare public commitments along the entire matched action shape and
    # current pot/call/stack state. No observed current action is a feature.
    nums=(d["pot_committed_bb"],d["call_bb"],d["behind_bb"],
        *(v for o in opp for v in (o["behind_bb"],o["street_committed_bb"],o["effective_behind_bb"])),
        *(x[2] for x in prefix if x[0]!="board"))
    return key,nums

def near(a,b,tol):
    if len(a)!=len(b):return False
    if tol is None:return True
    if tol==0:return all(abs(x-y)<1e-8 for x,y in zip(a,b))
    # Symmetric relative tolerance, with 0.25 BB floor for small wagers.
    return all(abs(x-y)<=max(0.25,tol*max(abs(x),abs(y)))+1e-8 for x,y in zip(a,b))

def base_session(session):
    # Conservatively group a session and its letter-suffixed partitions.
    return re.sub(r"[a-z]+$","",session)

def selftest():
    h=["Ah","Kh"];b=["Qh","2h","7c","Js"]
    m=dict(zip(SUITS,"hscd"))
    tr=lambda cards:[c[0]+m[c[1]] for c in cards]
    need(canonical(h,b)==canonical(tr(h),tr(b)),"suit canonicalization failure")
    need(canonical(h,b)==canonical(h[::-1],b[2::-1]+b[3:]),"flop permutation failure")
    need(features(h,b)==features(tr(h),tr(b)),"feature suit invariance failure")
    need(rank5(["Ah","2h","3h","4h","5h"])==(8,5),"wheel straight flush failure")
    need(rank5(["Ac","Ad","Ah","Ks","Kd"])==(6,14,13),"full house failure")
    need(not near((2.,),(4.,),.25) and near((2.,),(2.2,),.10),"sizing tolerance failure")
    need(base_session("100b")==base_session("100"),"session grouping failure")

def label(t):return "unbounded" if t is None else str(int(t*100))+"pct"

def tv(a,b):
    na=sum(a.values());nb=sum(b.values())
    if not na or not nb:return None
    return .5*sum(abs(a[k]/na-b[k]/nb) for k in set(a)|set(b))

def summarize(q,matches):
    actions=C.Counter(x[4] for x in matches)
    hands={x[1] for x in matches}
    sessions=C.Counter(x[2] for x in matches)
    actors=C.Counter(x[3] for x in matches)
    n=len(matches)
    # These are descriptive concentration flags, not independent samples or CIs.
    return {"n":n,"hands":len(hands),"sessions":len(sessions),"actors":len(actors),
            "max_session_share":max(sessions.values(),default=0)/max(1,n),
            "max_actor_share":max(actors.values(),default=0)/max(1,n),
            "actions":actions,"other_actor":sum(x[3]!=q[3] for x in matches)}

def main():
    start=time.monotonic()
    report={"seed":SEED,"query_cap_per_street_cohort":N_QUERY,"errors":[],
        "limitations":["Stratified query sample, not population-weighted overall coverage.",
        "Same full public action shape and active positions required at both card levels; no generalization across different lines.",
        "Feature mode approximates made hands, draw ranks, suit blockers, board texture; not equity or clean outs.",
        "Participant pseudonyms are not verified identity; base session grouping is conservative, not proof of independence.",
        "Human and AI kept separate. AI has one named actor so human diversity gate is inapplicable.",
        "Eligibility thresholds are exploratory, not statistical calibration or advice.",
        "Exact sizes and tolerance compare increments in BB; 0.25 BB floor applies only nonzero tolerance.",
        "Only six-handed 100BB no-ante cash games; no tournament transfer."]}
    try:
        selftest();report["selftest"]="pass"
        rng=random.Random(SEED)
        grouped=C.defaultdict(list)
        pools={level:C.defaultdict(list) for level in LEVELS}
        con=sqlite3.connect(DB)
        need(con.execute("PRAGMA integrity_check").fetchone()[0]=="ok","source DB corrupt")
        need(con.execute("SELECT count(DISTINCT source_path) FROM decisions").fetchone()[0]==10000,"source hands incomplete")
        index_start=time.monotonic()
        raw_state_bytes=0
        compressed_state_bytes=0
        for id,path,session,cohort,street,state_json,action in con.execute(
            "SELECT id,source_path,session,cohort,street,state_json,action FROM decisions ORDER BY id"):
            blob=state_json.encode("utf-8")
            raw_state_bytes+=len(blob)
            compressed_state_bytes+=len(zlib.compress(blob,level=3))
            d=json.loads(state_json)
            need("action" not in d and "amount_bb" not in d,"label leakage into stored state")
            entries={}
            for level in LEVELS:
                if street=="preflop" and level=="features":continue
                key,nums=context(d,level)
                entry=(id,path,base_session(session),d["actor"],action,nums)
                pools[level][(cohort,key)].append(entry)
                entries[level]=(key,entry)
            grouped[(cohort,street)].append(entries)
        con.close()
        report["input_decisions"]=sum(map(len,grouped.values()))
        report["index_build_seconds"]=time.monotonic()-index_start
        report["storage_diagnostic"]={"existing_sqlite_bytes":DB.stat().st_size,"raw_state_json_bytes":raw_state_bytes,"per_record_zlib_bytes":compressed_state_bytes,"note":"Lossless state payload only; not a compact database size."}
        results={}
        for (cohort,street),rows in sorted(grouped.items()):
            sample=rng.sample(rows,min(N_QUERY,len(rows)))
            out={"population":len(rows),"queries":len(sample),"levels":{}}
            for level in LEVELS:
                if street=="preflop" and level=="features":continue
                stats={label(t):C.Counter() for t in SIZES}
                sums={label(t):C.Counter() for t in SIZES}
                tvs={label(t):[] for t in SIZES}
                timings=[]
                for item in sample:
                    tick=time.perf_counter()
                    key,q=item[level]
                    candidates=[x for x in pools[level][(cohort,key)] if x[2]!=q[2]]
                    baseline=None
                    prior=-1
                    for tol in SIZES:
                        name=label(tol)
                        matches=[x for x in candidates if near(q[5],x[5],tol)]
                        s=summarize(q,matches)
                        need(s["n"]>=prior,"nonmonotonic match coverage")
                        prior=s["n"]
                        z=stats[name]
                        z["queries"]+=1
                        for threshold in (1,5,10,30):
                            z["decisions_ge_"+str(threshold)]+=s["n"]>=threshold
                            z["hands_ge_"+str(threshold)]+=s["hands"]>=threshold
                        if s["n"]:
                            z["nonempty"]+=1
                            for field in ("n","hands","sessions","actors","max_session_share","max_actor_share","other_actor"):
                                sums[name][field]+=s[field]
                            if s["other_actor"]>=10:z["other_actor_ge_10"]+=1
                        gate=s["hands"]>=10 and s["sessions"]>=5 and s["max_session_share"]<=.4
                        if cohort=="human_candidate":gate=gate and s["actors"]>=3 and s["max_actor_share"]<=.5
                        z["exploratory_eligible"]+=gate
                        if tol==0:baseline=s
                        elif baseline["n"]>=5 and s["n"]>=5:
                            tvs[name].append(tv(baseline["actions"],s["actions"]))
                    timings.append((time.perf_counter()-tick)*1000)
                timings.sort()
                level_result={}
                for name,z in stats.items():
                    n=z["nonempty"]
                    ts=sorted(tvs[name])
                    level_result[name]={"counts":dict(z),
                        "means_nonempty":{k:v/n for k,v in sums[name].items()} if n else {},
                        "action_frequency_tv_vs_exact":{"n":len(ts),"mean":sum(ts)/len(ts) if ts else None,
                            "p90":ts[math.ceil(.9*len(ts))-1] if ts else None}}
                out["levels"][level]=level_result
                out.setdefault("lookup_ms",{})[level]={"p50":timings[math.ceil(.5*len(timings))-1],"p95":timings[math.ceil(.95*len(timings))-1],"note":"CI in-memory lookup plus all five tolerance summaries; not phone benchmark."}
            results[cohort+":"+street]=out
        report["results"]=results
        need(len(results)==8,"missing street/cohort")
    except Exception as e:
        report["errors"].append(repr(e))
    report["seconds"]=time.monotonic()-start
    REPORT.write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2),flush=True)
    return int(bool(report["errors"]))

if __name__=="__main__":
    raise SystemExit(main())
