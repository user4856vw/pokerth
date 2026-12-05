#!/usr/bin/env python3
"""Bounded exploratory audit; not a representative professional strategy study."""
import collections
import json
import math
import random
import re
import tomllib
import urllib.parse
from pathlib import Path
import probe_historical_remote as remote

REVISION = "6acb5afb6f43082e6a468fde578890d9188be393"
# Existing pinned upstream reference; only exact path matches are compared.
UPSTREAM = "e47fbd5816372360bade4de5d712346fe1bb70f6"
CARD = re.compile(r"(?:[2-9TJQKA][cdhs]){2}")
BOARD = re.compile(r"(?:[2-9TJQKA][cdhs])+")
SEED = 20261205

def audit(row):
    actions = row.get("actions")
    if not isinstance(actions,list) or not actions or actions == ["["]:
        return "missing_or_placeholder", 0, 0
    if row.get("variant") != "NT":
        return "other_variant", 0, 0
    try:
        stacks = [float(x) for x in row["starting_stacks"]]
        antes = [float(x) for x in row["antes"]]
        blinds = [float(x) for x in row["blinds_or_straddles"]]
        n = len(stacks)
        if n < 2 or len(antes)!=n or len(blinds)!=n:
            return "unsupported_stack_shape",0,0
        if not all(math.isfinite(x) and x>=0 for x in stacks+antes+blinds):
            return "unsupported_stack_values",0,0
        spent = [a+b for a,b in zip(antes,blinds)]
        bet = blinds[:]
        hole = {}
        folded = set()
        board = ""
        decisions = known = 0
        def valid():
            return all(-1e-7 <= s <= t+1e-7 for s,t in zip(spent,stacks))
        if not valid(): return "ledger_inconsistent",0,0
        for line in actions:
            if not isinstance(line,str): return "syntax_invalid",0,0
            w=line.split("#",1)[0].split()
            if not w: continue
            if w[:2]==["d","dh"] and len(w)==4:
                if not re.fullmatch(r"p[1-9][0-9]*",w[2]): return "syntax_invalid",0,0
                i=int(w[2][1:])-1
                if not 0<=i<n: return "syntax_invalid",0,0
                if CARD.fullmatch(w[3]): hole[i]=w[3]
                elif not re.fullmatch(r"(?:\?\?|[2-9TJQKA][cdhs]){2}",w[3]):
                    return "unsupported_hole_encoding",0,0
                continue
            if w[:2]==["d","db"] and len(w)==3:
                if not BOARD.fullmatch(w[2]): return "unsupported_board_encoding",0,0
                board+=w[2]
                if len(board) not in (6,8,10): return "unsupported_board_sequence",0,0
                bet=[0.0]*n
                continue
            if not re.fullmatch(r"p[1-9][0-9]*",w[0]) or len(w)<2:
                return "unsupported_action",0,0
            i=int(w[0][1:])-1
            if not 0<=i<n: return "syntax_invalid",0,0
            kind=w[1]
            if kind=="sm": continue # showdown disclosure never backfills earlier decisions
            if kind not in ("f","cc","cbr") or len(w)!=(3 if kind=="cbr" else 2):
                return "unsupported_action",0,0
            if i in folded: return "ledger_inconsistent",0,0
            decisions+=1
            known+=i in hole
            if kind=="f": folded.add(i); continue
            if kind=="cc": amount=min(max(bet)-bet[i],stacks[i]-spent[i])
            else: amount=float(w[2])-bet[i]
            if not math.isfinite(amount) or amount< -1e-7: return "ledger_inconsistent",0,0
            bet[i]+=amount
            spent[i]+=amount
            if not valid(): return "ledger_inconsistent",0,0
        return ("basic_ledger_pass" if decisions else "no_decisions"),decisions,known
    except (ValueError,TypeError,KeyError,IndexError):
        return "unsupported_or_invalid_fields",0,0

def cohort(row):
    source=str(row.get("source_file") or "").lower()
    return "pluribus_path" if "pluribus" in source else "other_source"

def main():
    report={"seed":SEED,"expected_revision":REVISION,"strata":[],
            "upstream_comparisons":[],"limitations":["Basic ledger only: no full poker rules, side-pot settlement or action-order validation.",
            "REST offsets stratified across dataset order, not verified shard boundaries.",
            "Known cards counted only from prior deal actions, not showdown.",
            "Source-path Pluribus labels are provisional, not verified human identity."]}
    errors=[]
    try:
        meta=json.loads(remote.fetch("https://huggingface.co/api/datasets/"+remote.DATASET))
        report["observed_revision"]=meta.get("sha")
        if meta.get("sha")!=REVISION: raise ValueError("Dataset revision changed")
        ctx={"config":"default","split":"train"}
        first=remote.api("rows",**ctx,offset=0,length=1)
        total=first["num_rows_total"]
        report["reported_rows"]=total
        rng=random.Random(SEED)
        # One random 10-row block per equal-width stratum; cluster sample.
        # Deliberately modest diagnostic sample, no population confidence claim.
        candidates=[]
        for i in range(12):
            lo=i*total//12
            hi=(i+1)*total//12
            offset=rng.randrange(lo,hi-9)
            try:
                rows=remote.api("rows",**ctx,offset=offset,length=10)["rows"]
                if len(rows)!=10: raise ValueError("Incomplete block")
                counts=collections.Counter()
                decisions=known=0
                paths=[]
                for item in rows:
                    row=item["row"]
                    status,d,k=audit(row)
                    counts[cohort(row)+":"+status]+=1
                    decisions+=d;known+=k
                    path=str(row.get("source_file") or "")
                    paths.append(path)
                    if len(candidates)<24 and path.endswith(".phh"):
                        candidates.append((path,row.get("actions")))
                report["strata"].append({"offset":offset,"counts":dict(counts),
                    "decisions_basic_pass":decisions,"known_at_decision":known,"source_paths":paths})
            except Exception as e:
                errors.append({"offset":offset,"error":str(e)})
        # Targeted source discovery: bounded projection of early shard(s).
        # Dataset order may place curated studies near the beginning.
        try:
            import pyarrow.parquet as pq
            files=remote.api("parquet")["parquet_files"]
            report["parquet_shards"]=len(files)
            for f in files[:2]:
                with remote.RemoteFile(f["url"],f["size"]) as rf:
                    p=pq.ParquetFile(rf,pre_buffer=False)
                    found=[]
                    for batch in p.iter_batches(batch_size=2048,row_groups=[0],columns=["source_file"]):
                        for value in batch.column(0).to_pylist():
                            if value and "pluribus" in str(value).lower() and len(found)<10:
                                found.append(value)
                    report.setdefault("targeted_shards",[]).append({"shard":f["filename"],
                        "rows":p.metadata.num_rows,"pluribus_path_examples":found})
        except Exception as e:
            errors.append({"targeted_projection":str(e)})
        # Compare up to three exact upstream paths, without guessing file names.
        for path,actions in candidates[:3]:
            clean=path.removeprefix("./")
            if not clean.startswith("data/"): clean="data/"+clean
            if ".." in clean.split("/"): continue
            url="https://raw.githubusercontent.com/uoftcprg/phh-dataset/"+UPSTREAM+"/"+urllib.parse.quote(clean,safe="/")
            entry={"source_file":path,"upstream_url":url}
            try:
                raw=tomllib.loads(remote.fetch(url).decode())
                entry.update(equal_actions=raw.get("actions")==actions,
                             upstream_action_count=len(raw.get("actions",[])))
            except Exception as e: entry["error"]=str(e)
            report["upstream_comparisons"].append(entry)
    except Exception as e:
        errors.append({"fatal":str(e)})
    report["errors"]=errors
    report["response_body_bytes"]=remote.used
    report["sampled_rows"]=sum(sum(s["counts"].values()) for s in report["strata"])
    Path("historical-integrity-report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))
    return 0 if report["sampled_rows"]==120 and not errors else 1

if __name__=="__main__":
    raise SystemExit(main())
