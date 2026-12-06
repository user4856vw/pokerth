#!/usr/bin/env python3
"""Paired internal evidence accounting audit; not a claim of Bayesian independence."""
import collections as C
import itertools as I
import json
import math
import sqlite3
import time
from pathlib import Path
from audit_pluribus_full import DB, need
from audit_pluribus_prediction import action_class, scores, bootstrap
from audit_pluribus_matching import base_session
from audit_pluribus_backoff import Row, keys_for, train, tune, grouped, disjoint, STAGES, SEED, OUTER, INNER
from audit_pluribus_calibration import (raw_records, selected, fit_calibration, calibrated,
    summary, uniform, mix, selftest as calibration_selftest)

REPORT=Path("pluribus-evidence-report.json")
FLOOR=.001
BUDGET=.005
# Fixed candidate grid. Each estimator uses a structural final floor.
GRID=[("skip_identical",20,.01),("disjoint",20,.003),("disjoint",20,.01),
      ("disjoint",50,.003),("complement",20,.003),("complement",50,.003),
      ("single_uniform",3,.003),("single_uniform",10,.003),("single_uniform",20,.003)]
LABELS=["p008"]+[f"{m}_a{a}_e{e}" for m,a,e in GRID]

def names_for(level):
    names=["base","public0","public1","public_board"]
    if level in ("card0","card1"):names+=["card0","card1"][:1+("card0","card1").index(level)]
    elif level in ("combined0","combined1","exact_line"):names+=["combined0","combined1","exact_line"][:1+("combined0","combined1","exact_line").index(level)]
    return names

def build_bits(rows,tab):
    # Local bit indices correspond one-to-one to unique source decision IDs.
    # Bytearrays avoid repeatedly allocating large integers while building nodes.
    seen=set();nodes={};classes=[0,0,0]
    for i,r in enumerate(rows):
        need(r.id not in seen,"duplicate training decision ID");seen.add(r.id)
        bit=1<<i
        classes[r.y]|=bit
        j=i//8;v=1<<(i%8)
        for k in r.keys.values():
            buf=nodes.setdefault(k,bytearray())
            if len(buf)<=j:buf.extend(b"\0"*(j+1-len(buf)))
            buf[j]|=v
    nodes={k:int.from_bytes(v,"little") for k,v in nodes.items()}
    for k,node in tab.items():
        b=nodes[k]
        need([ (b&c).bit_count() for c in classes]==node.y,"bitset/count disagreement")
    return nodes,classes

def counts(bits,classes):
    return tuple((bits&c).bit_count() for c in classes)

def posterior(y,p,a):
    n=sum(y)
    return tuple((v+a*q)/(n+a) for v,q in zip(y,p))

def accounting(nodes,classes,r,level):
    items=[(name,nodes.get(r.keys[name],0)) for name in names_for(level)]
    items=[(n,b) for n,b in items if b]
    need(bool(items),"missing evidence path")
    union=0;total=0;identical=0;nonadjacent_identical=0;partial=0;nested=0;edges=[]
    seen=set();prev=None
    for name,b in items:
        if b in seen:nonadjacent_identical+=1
        seen.add(b)
        if prev is not None:
            inter=(prev&b).bit_count()
            identical+=prev==b
            nested+=(b&~prev)==0 and prev!=b
            partial+=bool(inter and (b&~prev) and (prev&~b))
            edges.append((prev.bit_count(),b.bit_count(),inter))
        total+=b.bit_count();union|=b;prev=b
    # Assign every observed ID to its narrowest/latest matching node, including
    # partially overlapping public/card contexts. The resulting shells partition
    # the union; no decision contributes to two shells.
    later=0;shells=[]
    for name,b in reversed(items):
        shell=b&~later;shells.append((name,shell));later|=b
    shells.reverse()
    need(later==union and sum(b.bit_count() for _,b in shells)==union.bit_count(),"disjoint partition failure")
    direct=items[-1][1]
    need(shells[-1][1]==direct,"terminal evidence changed")
    return items,shells,{"nodes":len(items),"identical_adjacent":identical,
       "repeated_sets":nonadjacent_identical,"nested_edges":nested,"partial_overlap_edges":partial,
       "total_node_memberships":total,"unique_ids":union.bit_count(),"redundant_memberships":total-union.bit_count(),
       "edges":edges},union

def candidates(nodes,classes,r,level):
    items,shells,a,union=accounting(nodes,classes,r,level)
    u=uniform(r.mask)
    direct=counts(items[-1][1],classes)
    # Cache counts once per query across all candidate configurations.
    seen=set();unique=[]
    for name,b in items:
        if b not in seen:unique.append((name,counts(b,classes)));seen.add(b)
    shell_counts=[(name,counts(b,classes)) for name,b in shells if b]
    complement=counts(union&~items[-1][1],classes)
    result=[]
    for method,alpha,e in GRID:
        if method=="single_uniform":
            p=posterior(direct,u,alpha)
        elif method=="complement":
            p=posterior(direct,posterior(complement,u,3),alpha)
        else:
            p=u
            for name,y in unique if method=="skip_identical" else shell_counts:
                p=posterior(y,p,3 if name=="base" else alpha)
        p=mix(p,r.mask,e)
        need(abs(sum(p)-1)<1e-8 and all((v>0)==m for v,m in zip(p,r.mask)),"invalid probability mask")
        need(min(v for v,m in zip(p,r.mask) if m)>=FLOOR-1e-12,"legal floor violated")
        result.append(p)
    return result,a,[(n,counts(b,classes)) for n,b in shells]

def prepare_fold(fit,query,human):
    tab=train(fit)
    nodes,classes=build_bits(fit,tab)
    raw=raw_records(tab,query,human)
    return raw,nodes,classes

def collect(raw,nodes,classes,policy):
    out=[]
    for rec in selected(raw,policy):
        r,b,p,level,_=rec
        if level=="abstain":
            out.append((rec,[],None,None))
        else:
            ps,a,shells=candidates(nodes,classes,r,level)
            out.append((rec,ps,a,shells))
    return out

def fit_method(inner,cfg):
    acc=[x for x in inner if x[0][3]!="abstain"]
    rows=[x[0][0] for x in acc]
    if not rows:return 0,[]
    probs=[[calibrated(x[0],cfg) for x in acc]]+[[x[1][i] for x in acc] for i in range(len(GRID))]
    trials=[{"method":name,**summary(p,rows)} for name,p in zip(LABELS,probs)]
    b=trials[0]
    good=[i for i,x in enumerate(trials[1:],1)
          if x["log_loss"]<=b["log_loss"]+BUDGET and x["brier"]<=b["brier"]+BUDGET
          and x["tail_1pct_mean_loss"]<=b["tail_1pct_mean_loss"]]
    # Choose lowest mean log loss among qualifying candidates, with tail tie-break.
    # Keep P0-008 if no candidate qualifies.
    winner=min(good,key=lambda i:(trials[i]["log_loss"],trials[i]["tail_1pct_mean_loss"],i)) if good else 0
    return winner,trials

def selftest():
    calibration_selftest()
    mask=(True,True,True)
    # Deliberately overlapping, non-nested sets and identical sets with different names.
    keys={n:n for n in names_for("exact_line")}
    r=Row("q","q","s","a",0,mask,keys)
    bits=dict(zip(keys,[63,31,31,15,28,12,12]))
    classes=(0b010101,0b101010,0)
    _,shells,a,union=accounting(bits,classes,r,"exact_line")
    need(a["identical_adjacent"]==2 and a["partial_overlap_edges"]==1,"overlap classification")
    need(union==63 and sum(b.bit_count() for _,b in shells)==6,"shell partition")
    need(shells[-1][1]==12,"terminal shell")
    ps,_,_=candidates(bits,classes,r,"exact_line")
    need(len(ps)==len(GRID),"candidate count")
    r2=Row("q2","q2","s","a",1,(True,True,False),keys)
    ps,_,_=candidates(bits,classes,r2,"exact_line")
    need(all(p[2]==0 for p in ps),"illegal action floor")

def aggregate(records,seed):
    # rows: r,level,p008,public008,candidates,chosen,method,accounting
    acc=[x for x in records if x[1]!="abstain"]
    def evaluate(rr,details):
        if not rr:return {}
        rows=[x[0] for x in rr]
        raw=[x[2] for x in rr];pub=[x[3] for x in rr];new=[x[5] for x in rr]
        result={"p008":summary(raw,rows,details),"public008":summary(pub,rows,details),"selected":summary(new,rows,details)}
        for name,other in (("vs_p008",raw),("vs_public008",pub)):
            pairs=[]
            for r,p,q in zip(rows,new,other):
                a=scores(p,r.y);b=scores(q,r.y);pairs.append((r.session,a[0]-b[0],a[1]-b[1]))
            result[name]=bootstrap(pairs,seed)
        return result
    variants={}
    if acc:
        rows=[x[0] for x in acc]
        variants={name:summary([x[4][i] for x in acc],rows) for i,name in enumerate(LABELS[1:])}
    audit=C.Counter();by_level=C.defaultdict(C.Counter)
    for x in acc:
        a=x[7]
        for k,v in a.items():
            if k!="edges":audit[k]+=v;by_level[x[1]][k]+=v
        audit["queries"]+=1;by_level[x[1]]["queries"]+=1
        audit["queries_with_repeated_sets"]+=a["repeated_sets"]>0
        audit["queries_with_partial_overlap"]+=a["partial_overlap_edges"]>0
        by_level[x[1]]["queries_with_repeated_sets"]+=a["repeated_sets"]>0
    return {"n":len(records),"accepted":len(acc),"coverage":len(acc)/len(records),
       "all":evaluate(records,True),"accepted_only":evaluate(acc,True),
       "fixed_candidates_accepted":variants,"accounting":dict(audit),
       "accounting_by_level":{k:dict(v) for k,v in by_level.items()},
       "selected_methods":dict(C.Counter(x[6] for x in acc))}

def main():
    report={"seed":SEED,"errors":[],"grid":GRID,"floor":FLOOR,"mean_budget":BUDGET,
       "limitations":["Same P0-007/008 grouped partitions; paired diagnostic, not independent confirmation.",
        "Actual decision-ID membership is audited, but distinct decisions may still share hands/participants/sessions.",
        "Skip-identical removes exact repetitions only, not partial overlap.",
        "Disjoint assigns each ID to the latest matching node; order is an explicit heuristic, not a proof of Bayesian optimality.",
        "Complement prior uses union minus terminal observations, not independent external evidence.",
        "Fixed original eligibility and P0-008 calibration selected within each outer development partition.",
        "Selection gate compares accepted queries only; abstention uses identical P0-008 public fallback.",
        "No sizing/EV prediction, no tournament transfer, no production implementation."]}
    start=time.monotonic()
    try:
        selftest();report["selftest"]="pass"
        con=sqlite3.connect(DB)
        need(con.execute("PRAGMA integrity_check").fetchone()[0]=="ok","source integrity")
        need(con.execute("SELECT count(DISTINCT source_path) FROM decisions").fetchone()[0]==10000,"source hands incomplete")
        buckets=C.defaultdict(list)
        for id,h,s,c,street,js,a in con.execute("SELECT id,source_path,session,cohort,street,state_json,action FROM decisions ORDER BY id"):
            d=json.loads(js);mask=tuple(d["legal_mask"]);y=action_class(a)
            need(mask[y] and "action" not in d and "amount_bb" not in d,"legal mask or label leakage")
            buckets[(c,street)].append(Row(id,h,base_session(s),d["actor"],y,mask,keys_for(d)))
        report["input_decisions"]=sum(map(len,buckets.values()))
        need(report["input_decisions"]==91356 and len(buckets)==8,"unexpected corpus")
        report["results"]={}
        for bi,((cohort,street),rows) in enumerate(sorted(buckets.items())):
            human=cohort=="human_candidate";parts=grouped(rows,OUTER,SEED)
            records=[];fold_reports=[];seen=set();cases=[]
            for fi,te in enumerate(parts):
                tr=list(I.chain.from_iterable(p for j,p in enumerate(parts) if j!=fi));disjoint(tr,te)
                ip=grouped(tr,INNER,SEED+fi+1);inner=[];inner_blocks=[]
                for ii,va in enumerate(ip):
                    fit=list(I.chain.from_iterable(p for j,p in enumerate(ip) if j!=ii))
                    disjoint(fit,va);disjoint(fit,te);disjoint(va,te)
                    raw,nodes,classes=prepare_fold(fit,va,human)
                    inner.extend(raw);inner_blocks.append((raw,nodes,classes))
                need(len(inner)==len(tr),"inner coverage mismatch")
                policy,_=tune([(r,s,b,ps) for r,s,b,ps,_ in inner])
                inner_sel=selected(inner,policy)
                cfg,_,passed=fit_calibration(inner_sel);bcfg,_,bpassed=fit_calibration(inner_sel,True)
                del inner_sel,inner
                inner_acc=[]
                for raw,nodes,classes in inner_blocks:
                    inner_acc.extend(collect(raw,nodes,classes,policy))
                winner,trials=fit_method(inner_acc,cfg)
                del inner_acc,inner_blocks,raw,nodes,classes
                raw,nodes,classes=prepare_fold(tr,te,human)
                fold_records=[];fold_cases=[]
                for rec,ps,a,shells in collect(raw,nodes,classes,policy):
                    r,b,p,level,_=rec
                    need(r.id not in seen,"duplicate outer prediction");seen.add(r.id)
                    cb=calibrated(rec,bcfg,True)
                    old=calibrated(rec,cfg) if level!="abstain" else cb
                    new=ps[winner-1] if level!="abstain" and winner else old
                    if level!="abstain":
                        need(min(v for v,m in zip(new,r.mask) if m)>=FLOOR-1e-12 or not winner,"selected floor")
                        fold_cases.append((scores(old,r.y)[0],r.id,r,level,old,new,a,shells))
                    fold_records.append((r,level,old,cb,ps,new,LABELS[winner],a))
                for loss,id,r,level,old,new,a,shells in sorted(fold_cases,key=lambda x:(x[0],x[1]),reverse=True)[:5]:
                    js,act,amt=con.execute("SELECT state_json,action,amount_bb FROM decisions WHERE id=?",(id,)).fetchone()
                    items,_,_,_=accounting(nodes,classes,r,level)
                    cases.append({"id":id,"fold":fi,"level":level,"observed_action":act,"amount_bb":amt,
                       "state":json.loads(js),"p008":old,"selected":new,"p008_loss":loss,"selected_loss":scores(new,r.y)[0],
                       "node_counts":[(n,counts(b,classes)) for n,b in items],"disjoint_shell_counts":shells,"accounting":a})
                del raw,nodes,classes,fold_cases
                records.extend(fold_records)
                fold_reports.append({"fold":fi,"policy":policy,"p008_config":cfg,"p008_gate":passed,
                   "public_config":bcfg,"public_gate":bpassed,"selected":LABELS[winner],
                   "inner_trials":trials,"test_n":len(fold_records),"test_accepted":sum(x[1]!="abstain" for x in fold_records)})
            need(len(seen)==len(rows),"outer coverage mismatch")
            report["results"][cohort+":"+street]={"aggregate":aggregate(records,SEED+bi*100),
               "folds":fold_reports,"worst_p008_cases":sorted(cases,key=lambda x:x["p008_loss"],reverse=True)[:5]}
            print("Finished "+cohort+":"+street,flush=True)
        con.close()
    except Exception as e:
        report["errors"].append(repr(e))
    report["seconds"]=time.monotonic()-start
    REPORT.write_text(json.dumps(report,indent=2)+"\n")
    compact={k:v for k,v in report.items() if k!="results"}
    compact["results"]={}
    for k,v in report.get("results",{}).items():
        a=v["aggregate"]
        def slim(d):
            return {k:{x:y for x,y in v.items() if x not in ("class_calibration","top_label_calibration")} for k,v in d.items()}
        compact["results"][k]={**{k:v for k,v in a.items() if k not in ("all","accepted_only")},
          "all":slim(a["all"]),"accepted_only":slim(a["accepted_only"]),
          "folds":[{x:y for x,y in f.items() if x!="inner_trials"} for f in v["folds"]],
          "worst_p008_case":v["worst_p008_cases"][:1]}
    print(json.dumps(compact,indent=2),flush=True)
    return int(bool(report["errors"]))

if __name__=="__main__":
    raise SystemExit(main())
