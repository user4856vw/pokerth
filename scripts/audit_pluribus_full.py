#!/usr/bin/env python3
"""Offline research audit; no trainer integration or strategic recommendations."""
import collections
import hashlib
import json
import math
import os
import random
import re
import sqlite3
import time
import warnings
from pathlib import Path
import probe_historical_remote as remote
from probe_pluribus_cohort import snapshots, FIELDS, REVISION, POSITIONS, cards

EXPECTED=10000
SEED=20261206
REPORT=Path("pluribus-full-report.json")
DB=Path("pluribus-reference.sqlite")
FIELDS_FULL=FIELDS+["finishing_stacks","ante_trimming_status"]
RANK="23456789TJQKA"
COLUMNS=("id","source_path","session","cohort","street","position","hand_class",
         "active_count","exact_prefix","shape_prefix","state_json","action","amount_bb")
INSERT="INSERT INTO decisions ("+",".join(COLUMNS)+") VALUES ("+",".join("?" for _ in COLUMNS)+")"

def need(ok,message):
    if not ok: raise ValueError(message)

def equal(a,b):
    return math.isclose(a,b,abs_tol=1e-8,rel_tol=0)

def replay(row,decisions,capture_legal=False):
    from pokerkit import HandHistory
    # Compare pre-action state immediately preceding each explicit betting action.
    # HandHistory can repair missing actions: reject any implicit betting actions.
    hh=HandHistory(**{k:row[k] for k in ("variant","antes","blinds_or_straddles",
                    "min_bet","starting_stacks","actions","players","ante_trimming_status")})
    bb=row["min_bet"]
    previous=None
    n=0
    operation_count=0
    previous_legal=None
    for state,action in hh.state_actions:
        ops=state.operations[operation_count:]
        operation_count=len(state.operations)
        betting=[o for o in ops if type(o).__name__ in ("Folding","CheckingOrCalling","CompletionBettingOrRaisingTo")]
        w=action.split("#",1)[0].split() if action else []
        explicit=len(w)>=2 and re.fullmatch(r"p[1-6]",w[0]) and w[1] in ("f","cc","cbr")
        if explicit:
            need(len(betting)==1,"missing/multiple independent betting operations")
            need(n<len(decisions) and previous is not None,"decision count mismatch")
            d=decisions[n];n+=1
            actor,call,pot,stacks,bets,statuses,street=previous
            i=int(w[0][1:])-1
            need(actor==i and POSITIONS[i]==d["position"],"actor mismatch")
            need(street==("preflop","flop","turn","river").index(d["street"]),"street mismatch")
            need(equal(call/bb,d["call_bb"]),"call mismatch")
            need(equal(pot/bb,d["pot_committed_bb"]),"pot mismatch")
            need(equal(stacks[i]/bb,d["behind_bb"]),"actor stack mismatch")
            need(sum(statuses)==d["active_count"],"active count mismatch")
            for o in d["opponents"]:
                j=POSITIONS.index(o["position"])
                need(statuses[j] and equal(stacks[j]/bb,o["behind_bb"]) and
                     equal(bets[j]/bb,o["street_committed_bb"]),"opponent state mismatch")
            if capture_legal:
                need(previous_legal is not None,"missing pre-action legal set")
                observed={"f":0,"cc":1,"cbr":2}[w[1]]
                need(previous_legal[observed],"observed action outside independent legal set")
                d["legal_mask"]=list(previous_legal)
            op=betting[0]
            need(op.player_index==i,"operation actor mismatch")
            if w[1]=="cc": need(equal(op.amount/bb,d["amount_bb"]),"call amount mismatch")
            if w[1]=="cbr": need(equal((op.amount-bets[i])/bb,d["amount_bb"]),"raise amount mismatch")
        else: need(not betting,"implicit betting action in independent replay")
        if capture_legal:
            previous_legal=(bool(state.can_fold()),bool(state.can_check_or_call()),
                            bool(state.can_complete_bet_or_raise_to())) if state.actor_index is not None else None
        previous=(state.actor_index,state.checking_or_calling_amount,state.total_pot_amount,
                  tuple(state.stacks),tuple(state.bets),tuple(state.statuses),state.street_index)
    need(n==len(decisions),"missing independent decisions")
    need(not state.status,"unfinished independent replay")
    need(list(state.stacks)==row["finishing_stacks"],"final settlement mismatch")

def private_projection(d):
    # The observed choice and its sizing are labels, not matcher inputs.
    return {k:v for k,v in d.items() if k not in ("action","amount_bb")}

def mutate(row,d,rng):
    # Swap all unseen cards with a random injective permutation of the unseen
    # deck, including undealt cards. Keep actor cards and already-dealt board.
    fixed=set(d["hole"]+d["board"])
    unseen=[r+s for r in RANK for s in "cdhs" if r+s not in fixed]
    shuffled=unseen[:];rng.shuffle(shuffled)
    mapping=dict(zip(unseen,shuffled))
    actions=[]
    for line in row["actions"]:
        w=line.split()
        if w[:2]==["d","dh"] or w[:2]==["d","db"] or (len(w)>=3 and w[1]=="sm"):
            # Only replace card tokens, not player IDs or numerical amounts.
            idx=3 if w[:2]==["d","dh"] else 2
            if len(w)>idx and re.fullmatch(r"(?:[2-9TJQKA][cdhs])+",w[idx]):
                w[idx]="".join(mapping.get(c,c) for c in cards(w[idx]))
                line=" ".join(w)
        actions.append(line)
    return dict(row,actions=actions)

def hand_class(hole):
    a,b=sorted(hole,key=lambda c:RANK.index(c[0]),reverse=True)
    return a[0]+b[0]+("" if a[0]==b[0] else "s" if a[1]==b[1] else "o")

def prefix_key(d,exact):
    if exact: return json.dumps(d["public_prefix"],separators=(",",":"))
    return json.dumps([[x[0],x[1]] for x in d["public_prefix"]],separators=(",",":"))

def main():
    report={"revision_expected":REVISION,"seed":SEED,"errors":[],"failure_examples":[],
            "limitations":["Only six-max 100BB no-ante Pluribus cash-game cohort.",
            "Human pseudonyms identify experiment participants, not verified legal identities.",
            "Preflop matching coverage is descriptive, not calibrated strategy or tournament applicability.",
            "Metamorphic tests on deterministic sample, not proof for every future implementation.",
            "Parquet body budget excludes dependency installation and protocol overhead."]}
    start=time.monotonic()
    counts=collections.Counter()
    signatures=set()
    seen_paths=set()
    session_set=set()
    rng=random.Random(SEED)
    leak_tests=0
    leak_hands=0
    con=None
    try:
        meta=json.loads(remote.fetch("https://huggingface.co/api/datasets/"+remote.DATASET))
        report["revision_observed"]=meta.get("sha")
        need(meta.get("sha")==REVISION,"dataset revision changed")
        import pyarrow.parquet as pq
        f=next(x for x in remote.api("parquet")["parquet_files"] if x["filename"]=="0000.parquet")
        if DB.exists(): DB.unlink()
        con=sqlite3.connect(DB)
        con.executescript("""
        CREATE TABLE decisions(id TEXT PRIMARY KEY, source_path TEXT NOT NULL, session TEXT NOT NULL,
          cohort TEXT NOT NULL, street TEXT NOT NULL, position TEXT NOT NULL, hand_class TEXT NOT NULL,
          active_count INTEGER NOT NULL, exact_prefix TEXT, shape_prefix TEXT,
          state_json TEXT NOT NULL, action TEXT NOT NULL, amount_bb REAL NOT NULL);
        """)
        # Exercise the actual insertion path before processing the corpus.
        con.execute("SAVEPOINT insert_smoke")
        test_row=("smoke#0","smoke","smoke","human_candidate","preflop","UTG","AA",6,"[]","[]","{}","fold",0.0)
        con.execute(INSERT,test_row)
        need(con.execute("SELECT id, action FROM decisions").fetchone()==("smoke#0","fold"),"SQLite insert smoke test failed")
        con.execute("ROLLBACK TO insert_smoke")
        con.execute("RELEASE insert_smoke")
        need(con.execute("SELECT count(*) FROM decisions").fetchone()[0]==0,"Smoke test rollback failed")
        report["sqlite_insert_smoke"]="pass"
        with remote.RemoteFile(f["url"],f["size"]) as rf:
            p=pq.ParquetFile(rf,pre_buffer=False)
            candidates=[]
            for rg in range(p.num_row_groups):
                paths=p.read_row_group(rg,columns=["source_file"],use_threads=False).column(0).to_pylist()
                indices=[i for i,path in enumerate(paths) if isinstance(path,str) and
                         re.fullmatch(r"pluribus/[^/]+/[^/]+\.phh",path)]
                if indices: candidates.append((rg,indices))
            report["located_rows"]=sum(len(v) for _,v in candidates)
            need(report["located_rows"]==EXPECTED,"unexpected cohort size")
            # Sample by ordinal independently of outcomes; test every decision in sampled hands.
            leak_ordinals=set(rng.sample(range(EXPECTED),100))
            ordinal=0
            for rg,indices in candidates:
                rows=p.read_row_group(rg,columns=FIELDS_FULL,use_threads=False).take(indices).to_pylist()
                for row in rows:
                    index=ordinal;ordinal+=1
                    path=row["source_file"]
                    session=path.split("/")[1]
                    counts["retrieved"]+=1
                    try:
                        need(path not in seen_paths,"duplicate source path")
                        seen_paths.add(path);session_set.add(session)
                        sig=hashlib.sha256(json.dumps([row[k] for k in ("players","starting_stacks","actions")],sort_keys=True).encode()).hexdigest()
                        need(sig not in signatures,"duplicate exact transcript")
                        signatures.add(sig)
                        ds,n_hole=snapshots(row)
                        need(n_hole==6 and all(d["hole"] for d in ds),"missing hole cards")
                        counts["basic_pass"]+=1
                        if index in leak_ordinals:
                            for d in ds:
                                changed,_=snapshots(mutate(row,d,rng))
                                match=next(x for x in changed if x["index"]==d["index"])
                                need(private_projection(d)==private_projection(match),"information boundary violation")
                                leak_tests+=1
                            leak_hands+=1
                        with warnings.catch_warnings(record=True) as caught:
                            warnings.simplefilter("always")
                            replay(row,ds,capture_legal=os.environ.get('HIST_CAPTURE_LEGAL')=='1')
                        counts["pokerkit_warnings"]+=len(caught)
                        counts["independent_pass"]+=1
                        for d in ds:
                            h=hand_class(d["hole"])
                            state=private_projection(d)
                            con.execute(INSERT,
                              (path+"#"+str(d["index"]),path,session,d["cohort"],d["street"],d["position"],h,
                               d["active_count"],prefix_key(d,True) if d["street"]=="preflop" else None,
                               prefix_key(d,False) if d["street"]=="preflop" else None,
                               json.dumps(state,separators=(",",":")),d["action"],d["amount_bb"]))
                        con.commit()
                        counts["persisted_hands"]+=1
                        counts["persisted_decisions"]+=len(ds)
                    except sqlite3.Error:
                        con.rollback()
                        raise
                    except Exception as e:
                        con.rollback()
                        counts["rejected"]+=1
                        counts["reason:"+str(e)]+=1
                        if len(report["failure_examples"])<25: report["failure_examples"].append({"path":path,"error":str(e)})
        con.execute("CREATE INDEX lookup_preflop ON decisions(cohort,street,hand_class,position,active_count,exact_prefix)")
        con.execute("CREATE INDEX lookup_shape ON decisions(cohort,street,hand_class,position,active_count,shape_prefix)")
        con.commit()
        # Leave entire source session out. Count comparables per decision, no future labels in key.
        # Coarse shape deliberately ignores sizes; not a recommendation.
        for key in ("exact_prefix","shape_prefix"):
            t=time.monotonic()
            query=f"""WITH per_session AS (
              SELECT hand_class,position,active_count,{key} AS k,session,count(*) AS n
              FROM decisions WHERE street='preflop' AND cohort='human_candidate'
              GROUP BY 1,2,3,4,5), totals AS (
              SELECT hand_class,position,active_count,k,sum(n) AS total FROM per_session GROUP BY 1,2,3,4)
              SELECT total-n,n FROM per_session JOIN totals USING(hand_class,position,active_count,k)"""
            bins=collections.Counter()
            for other,n in con.execute(query):
                bins["total"]+=n
                for threshold in (1,5,10,30):
                    if other>=threshold: bins["at_least_"+str(threshold)]+=n
            report.setdefault("preflop_coverage",{})[key]={"counts":dict(bins),"seconds":time.monotonic()-t}
        report["database_integrity"]=con.execute("PRAGMA integrity_check").fetchone()[0]
        report["database_rows"]=con.execute("SELECT count(*) FROM decisions").fetchone()[0]
        report["distribution"]=[dict(cohort=c,street=s,position=p,hand_class=h,count=n) for c,s,p,h,n in con.execute("SELECT cohort,street,position,hand_class,count(*) FROM decisions GROUP BY 1,2,3,4")]
        need(report["database_rows"]==counts["persisted_decisions"] and report["database_rows"]>0,"persisted decision count mismatch")
        need(con.execute("SELECT count(DISTINCT source_path) FROM decisions").fetchone()[0]==counts["persisted_hands"],"persisted hand count mismatch")
        need(sum(x["count"] for x in report["distribution"])==report["database_rows"],"distribution count mismatch")
        report["street_counts"]=[dict(cohort=c,street=s,count=n) for c,s,n in con.execute("SELECT cohort,street,count(*) FROM decisions GROUP BY 1,2")]
    except Exception as e:
        report["errors"].append(str(e))
    finally:
        if con is not None: con.close()
        report.update(counts=dict(counts),unique_paths=len(seen_paths),unique_signatures=len(signatures),
            sessions=len(session_set),metamorphic_hands=leak_hands,metamorphic_decisions=leak_tests,
            response_body_bytes=remote.used,seconds=time.monotonic()-start,
            sqlite_bytes=DB.stat().st_size if DB.exists() else 0)
        REPORT.write_text(json.dumps(report,indent=2)+"\n")
        print(json.dumps({k:v for k,v in report.items() if k!="distribution"},indent=2),flush=True)
    return 0 if not report["errors"] and counts["independent_pass"]==EXPECTED and counts["rejected"]==0 and counts["persisted_hands"]==EXPECTED and leak_hands==100 and report.get("database_integrity")=="ok" else 1

if __name__=="__main__":
    raise SystemExit(main())
