#!/usr/bin/env python3
"""Exploratory Pluribus audit, no deployment or frequency recommendations."""
import collections
import hashlib
import json
import random
import re
import tomllib
import urllib.parse
from pathlib import Path
import probe_historical_remote as remote

REVISION="6acb5afb6f43082e6a468fde578890d9188be393"
UPSTREAM="e47fbd5816372360bade4de5d712346fe1bb70f6"
CARD=re.compile(r"[2-9TJQKA][cdhs]")
SEED=20261206
POSITIONS=("SB","BB","UTG","HJ","CO","BTN")
FIELDS=["variant","players","starting_stacks","antes","blinds_or_straddles","min_bet","actions","hand","source_file"]

def cards(s):
    if not isinstance(s,str) or len(s)%2: raise ValueError("card encoding")
    c=[s[i:i+2] for i in range(0,len(s),2)]
    if not all(CARD.fullmatch(x) for x in c): raise ValueError("unknown or invalid card")
    return c

def snapshots(row):
    # Restricted 6-max 100BB no-ante, one named Pluribus cohort.
    # This is a decision ledger, not a complete rules or settlement validator.
    if row["variant"]!="NT" or len(row["players"])!=6 or row["players"].count("Pluribus")!=1:
        raise ValueError("unsupported player cohort")
    bb=row["min_bet"]
    if not isinstance(bb,(int,float)) or not bb>0: raise ValueError("invalid BB")
    if row["antes"]!=[0]*6 or row["blinds_or_straddles"]!=[bb/2,bb,0,0,0,0] or row["starting_stacks"]!=[100*bb]*6:
        raise ValueError("unsupported stakes/stack structure")
    stack=list(row["starting_stacks"])
    bet=list(row["blinds_or_straddles"])
    spent=bet[:]
    folded=set()
    hole={}
    seen=set()
    board=[]
    prefix=[]
    out=[]
    def new_cards(s):
        c=cards(s)
        if len(set(c))!=len(c) or seen.intersection(c): raise ValueError("duplicate card")
        seen.update(c)
        return c
    for ix,line in enumerate(row["actions"]):
        w=line.split("#",1)[0].split()
        if not w: continue
        if w[:2]==["d","dh"] and len(w)==4:
            i=int(w[2][1:])-1
            if prefix or i not in range(6) or i in hole: raise ValueError("deal sequence")
            hole[i]=new_cards(w[3])
            if len(hole[i])!=2: raise ValueError("hole length")
            continue
        if w[:2]==["d","db"] and len(w)==3:
            c=new_cards(w[2])
            if len(c)!=(3 if not board else 1) or len(board)+len(c)>5: raise ValueError("board sequence")
            board.extend(c);bet=[0]*6
            prefix.append(["board",c]);continue
        if not re.fullmatch(r"p[1-6]",w[0]) or len(w)<2: raise ValueError("unsupported action")
        i=int(w[0][1:])-1
        kind=w[1]
        if kind=="sm": continue
        if kind not in ("f","cc","cbr") or len(w)!=(3 if kind=="cbr" else 2):
            raise ValueError("unsupported action")
        active=[j for j in range(6) if j not in folded]
        behind=[stack[j]-spent[j] for j in range(6)]
        if i not in active or len(active)<2 or behind[i]<=0: raise ValueError("inactive actor")
        price=min(max(bet)-bet[i],behind[i])
        if price<0: raise ValueError("negative call")
        street={0:"preflop",3:"flop",4:"turn",5:"river"}[len(board)]
        # Only acting player's own private cards; public prefix excludes all deals.
        # Pairwise chips behind and contestable total stack are distinct quantities.
        opponents=[{"position":POSITIONS[j],"behind_bb":behind[j]/bb,
                     "street_committed_bb":bet[j]/bb,
                     "effective_behind_bb":min(behind[i],behind[j])/bb}
                    for j in active if j!=i]
        action="fold" if kind=="f" else ("call" if price else "check") if kind=="cc" else ("raise" if max(bet)>0 else "bet")
        amount=0 if kind=="f" else price if kind=="cc" else int(w[2])-bet[i]
        if amount<0 or amount>behind[i] or (kind=="cbr" and bet[i]+amount<=max(bet)):
            raise ValueError("invalid commitment")
        out.append({"index":ix,"actor":row["players"][i],"cohort":"AI" if row["players"][i]=="Pluribus" else "human_candidate",
                    "street":street,"position":POSITIONS[i],"hole":hole.get(i),"board":board[:],
                    "active_count":len(active),"pot_committed_bb":sum(spent)/bb,"call_bb":price/bb,
                    "behind_bb":behind[i]/bb,"opponents":opponents,"public_prefix":prefix[:],
                    "action":action,"amount_bb":amount/bb})
        if kind=="f": folded.add(i)
        else: bet[i]+=amount;spent[i]+=amount
        prefix.append([POSITIONS[i],action,amount/bb])
    if not out: raise ValueError("no decisions")
    return out,len(hole)

def main():
    report={"seed":SEED,"expected_revision":REVISION,"errors":[],"sample":[],"comparisons":[],
            "limitations":["First Parquet shard fully scanned for source paths; other shards not exhaustively inventoried.",
                "Sample is stratified across source sessions, not independent random player observations.",
                "Named human candidates are not individually identity-verified; no tournament transfer.",
                "Basic commitment reconstruction only; not full action-order, raise-reopening or settlement validation.",
                "Exact duplicate signatures are diagnostics, not proof of unique underlying deals."]}
    try:
        meta=json.loads(remote.fetch("https://huggingface.co/api/datasets/"+remote.DATASET))
        report["observed_revision"]=meta.get("sha")
        if meta.get("sha")!=REVISION: raise ValueError("revision mismatch")
        import pyarrow.parquet as pq
        files=remote.api("parquet")["parquet_files"]
        f=next(x for x in files if x["filename"]=="0000.parquet")
        by_session=collections.defaultdict(list)
        with remote.RemoteFile(f["url"],f["size"]) as rf:
            p=pq.ParquetFile(rf,pre_buffer=False)
            offset=0
            for batch in p.iter_batches(batch_size=8192,columns=["source_file"],use_threads=False):
                for i,path in enumerate(batch.column(0).to_pylist()):
                    if isinstance(path,str) and re.fullmatch(r"pluribus/[^/]+/[^/]+\.phh",path):
                        by_session[path.split("/")[1]].append((offset+i,path))
                offset+=batch.num_rows
            if offset!=p.metadata.num_rows: raise ValueError("incomplete shard projection")
        report["first_shard_rows"]=offset
        report["session_counts"]={k:len(v) for k,v in sorted(by_session.items())}
        all_paths=[path for items in by_session.values() for _,path in items]
        report["pluribus_rows_in_first_shard"]=len(all_paths)
        report["unique_source_paths"]=len(set(all_paths))
        # Fixed-size session-balanced sample without replacement by path.
        rng=random.Random(SEED)
        pools={k:list(dict((path,(i,path)) for i,path in v).values()) for k,v in by_session.items()}
        for v in pools.values(): rng.shuffle(v)
        selected=[]
        while len(selected)<100 and any(pools.values()):
            keys=[k for k,v in pools.items() if v];rng.shuffle(keys)
            for k in keys:
                if len(selected)==100: break
                selected.append(pools[k].pop())
        # Read selected rows from the same Parquet shard, avoiding REST rate limits.
        wanted=dict(selected)
        totals=collections.Counter()
        signatures=set()
        sample_rows=[]
        examples=[]
        with remote.RemoteFile(f["url"],f["size"]) as rf:
            p=pq.ParquetFile(rf,pre_buffer=False)
            offset=0
            for rg in range(p.num_row_groups):
                n=p.metadata.row_group(rg).num_rows
                indices=[i for i in wanted if offset<=i<offset+n]
                if indices:
                    table=p.read_row_group(rg,columns=FIELDS,use_threads=False)
                    rows=table.take([i-offset for i in indices]).to_pylist()
                    for i,row in zip(indices,rows):
                        path=wanted[i]
                        if row.get("source_file")!=path:
                            report["errors"].append({"path":path,"error":"offset/path mismatch"});continue
                        record={"path":path}
                        sample_rows.append(row)
                        try:
                            sig=hashlib.sha256(json.dumps([row.get(k) for k in ("players","starting_stacks","actions")],sort_keys=True).encode()).hexdigest()
                            record["duplicate_signature"]=sig in signatures;signatures.add(sig)
                            decisions,n_hole=snapshots(row)
                            record["dealt_seats"]=n_hole;record["decisions"]=len(decisions)
                            for d in decisions:
                                totals[d["cohort"]+":"+d["street"]+":all"]+=1
                                totals[d["cohort"]+":"+d["street"]+":known"]+=bool(d["hole"])
                            if len(examples)<4: examples.append({"path":path,"snapshot":decisions[0]})
                            record["status"]="ledger_pass"
                        except Exception as e: record.update(status="unsupported_or_invalid",error=str(e))
                        report["sample"].append(record)
                offset+=n
        report["decision_counts"]=dict(totals)
        report["snapshot_examples"]=examples
        # Compare ten randomly selected retrieved hands to exact pinned upstream files.
        for row in rng.sample(sample_rows,min(10,len(sample_rows))):
            path=row["source_file"]
            url="https://raw.githubusercontent.com/uoftcprg/phh-dataset/"+UPSTREAM+"/data/"+urllib.parse.quote(path,safe="/")
            entry={"path":path,"url":url}
            try:
                raw=tomllib.loads(remote.fetch(url).decode())
                entry["mismatched_fields"]=[k for k in FIELDS if k not in ("source_file","hand") and raw.get(k)!=row.get(k)]
                entry["hand_raw"]=raw.get("hand")
                entry["hand_converted"]=row.get("hand")
                entry["hand_normalized_equal"]=str(raw.get("hand"))==str(row.get("hand"))
            except Exception as e: entry["error"]=str(e)
            report["comparisons"].append(entry)
    except Exception as e: report["errors"].append({"fatal":str(e)})
    report["response_body_bytes"]=remote.used
    Path("pluribus-cohort-report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2),flush=True)
    return 0 if len(report["sample"])==100 and not report["errors"] else 1

if __name__=="__main__":
    raise SystemExit(main())
