#!/usr/bin/env python3
"""Internal nested grouped validation of a selective reference policy, not advice."""
import collections as C
import itertools as I
import json
import math
import random
import sqlite3
import time
from dataclasses import dataclass
from pathlib import Path
from audit_pluribus_full import DB, need
from audit_pluribus_prediction import make_keys, path, Counts, action_class, scores, means, bootstrap, selftest as prior_selftest, bucket
from audit_pluribus_matching import base_session, RANKS, STRAIGHTS

SEED=20261207
OUTER=3
INNER=2
ALPHA=20
MINIMUMS=(10,30,50)
STAGES=("card0","card1","combined0","combined1","exact_line")
REPORT=Path("pluribus-backoff-report.json")

@dataclass
class Row:
    id:str
    hand:str
    session:str
    actor:str
    y:int
    mask:tuple
    keys:dict

class Evidence(Counts):
    __slots__=("examples",)
    def __init__(self):
        super().__init__()
        self.examples={}
    def add(self,r):
        super().add(r)
        if len(self.examples)<3:self.examples.setdefault(r.hand,(r.id,r.y))

def keys_for(d):
    k=make_keys(d)
    mask=tuple(d["legal_mask"])
    need(len(mask)==3 and all(type(x) is bool for x in mask) and any(mask),"invalid legal mask")
    pub=path(k,"public")
    board=d["board"]
    br=[RANKS[c[0]] for c in board]
    texture=(tuple(sorted(C.Counter(br).values(),reverse=True)),
             tuple(sorted(C.Counter(c[1] for c in board).values(),reverse=True)),
             max((len(s&set(br)) for s in STRAIGHTS),default=0),
             bucket(max(br,default=0),(8,11,13,14)))
    pub=pub+[("public_board",(k["public"],texture))]
    ca=path(k,"cards")
    joint=path(k,"exact_line")
    # All keys are conditional on the independent legal action set.
    # No identity, hand ID, or observed action enters a model key.
    return {name:(mask,key) for name,key in pub+ca+joint}

def train(rows):
    table={}
    for r in rows:
        for key in r.keys.values():
            if key not in table:table[key]=Evidence()
            table[key].add(r)
    return table

def update(table,r,name,p,alpha=ALPHA):
    node=table.get(r.keys[name])
    if node is None:return p,None
    n=sum(node.y)
    need(all(r.mask[i] or node.y[i]==0 for i in range(3)),"illegal training count")
    return tuple((v+alpha*q)/(n+alpha) for v,q in zip(node.y,p)),node

def predictions(table,r,human):
    p=tuple(float(v)/sum(r.mask) for v in r.mask)
    p,_=update(table,r,"base",p,3)
    simple=p
    for name in ("public0","public1","public_board"):
        p,_=update(table,r,name,p)
    baseline=p
    out=[]
    # These are alternative model paths, not counts pooled across overlapping nodes.
    for chain in (("card0","card1"),("combined0","combined1","exact_line")):
        p=baseline
        for name in chain:
            p,node=update(table,r,name,p)
            support=len(node.hands) if node is not None and node.eligible(10,human) else 0
            out.append((p,support))
    for p in (simple,baseline,*(x[0] for x in out)):
        need(abs(sum(p)-1)<1e-8 and all((v>0)==m for v,m in zip(p,r.mask)),"invalid masked probability")
    return simple,baseline,out

def grouped(rows,folds,seed):
    groups=sorted({r.session for r in rows})
    random.Random(seed).shuffle(groups)
    where={g:i%folds for i,g in enumerate(groups)}
    parts=[[] for _ in range(folds)]
    for r in rows:parts[where[r.session]].append(r)
    need(all(parts),"empty split")
    return parts

def disjoint(a,b):
    need(not ({r.session for r in a}&{r.session for r in b}),"session split leakage")
    need(not ({r.hand for r in a}&{r.hand for r in b}),"hand split leakage")

def prepare(table,rows,human):
    out=[]
    for r in rows:
        simple,base,ps=predictions(table,r,human)
        out.append((r,simple,base,ps))
    return out

def tune(inner):
    # All inputs are inner out-of-fold predictions. Start with abstention and
    # permit a more specific stage only if it improves the current fallback
    # on the very same eligible queries, on both proper scoring rules.
    current=[scores(b,r.y) for r,_,b,_ in inner]
    policy={}
    trials=[]
    for i,name in enumerate(STAGES):
        grid=[]
        for minimum in MINIMUMS:
            n=0;dl=0.;db=0.;sessions=C.defaultdict(lambda:[0.,0])
            for j,(r,_,_,ps) in enumerate(inner):
                p,support=ps[i]
                if support<minimum:continue
                l,b=scores(p,r.y);ol,ob=current[j]
                n+=1;dl+=l-ol;db+=b-ob
                sessions[r.session][0]+=l-ol;sessions[r.session][1]+=1
            wins=sum(v[0]<0 for v in sessions.values())
            passed=(n>=30 and len(sessions)>=5 and dl<-.005*n and db<0 and wins>len(sessions)/2)
            grid.append({"min_hands":minimum,"n":n,"sessions":len(sessions),"session_wins":wins,
                         "delta_loss":dl/n if n else None,"delta_brier":db/n if n else None,
                         "total_delta_loss":dl,"pass":passed})
        eligible=[x for x in grid if x["pass"]]
        winner=min(eligible,key=lambda x:(x["total_delta_loss"],-x["min_hands"])) if eligible else None
        if winner:
            minimum=winner["min_hands"]
            policy[name]=minimum
            for j,(r,_,_,ps) in enumerate(inner):
                p,support=ps[i]
                if support>=minimum:current[j]=scores(p,r.y)
        trials.append({"stage":name,"grid":grid,"chosen":winner["min_hands"] if winner else None})
    return policy,trials

def choose(base,ps,policy):
    name="abstain";p=base
    for i,k in enumerate(STAGES):
        candidate,support=ps[i]
        if k in policy and support>=policy[k]:name=k;p=candidate
    return name,p

def metrics(records,seed):
    # A rejected reference is NOT displayed; public baseline is used only
    # to score the hybrid on the entire test set.
    if not records:return {}
    basic=[];base=[];hybrid=[];accepted=[];base_accepted=[]
    paired=[];paired_accepted=[];levels=C.Counter();per_level=C.defaultdict(list)
    calibration=C.defaultdict(lambda:[0,0.,0.]);groups=C.defaultdict(lambda:[0.,0])
    losses=[];worst=[]
    for r,s,b,p,name in records:
        sv=scores(s,r.y);bv=scores(b,r.y);pv=scores(p,r.y)
        basic.append(sv);base.append(bv);hybrid.append(pv)
        delta=(r.session,pv[0]-bv[0],pv[1]-bv[1]);paired.append(delta)
        levels[name]+=1;groups[r.session][0]+=delta[1];groups[r.session][1]+=1
        if name!="abstain":
            accepted.append(pv);base_accepted.append(bv);paired_accepted.append(delta)
            per_level[name].append((pv,bv))
            confidence=max(p);chosen=max(range(3),key=p.__getitem__)
            v=calibration[min(9,int(confidence*10))];v[0]+=1;v[1]+=confidence;v[2]+=chosen==r.y
            losses.append(pv[0]);worst.append((pv[0],r.id,r.y,p,name))
    losses.sort();worst.sort(reverse=True)
    return {"n":len(records),"simple_baseline":means(basic),"public_baseline":means(base),"hybrid":means(hybrid),
       "accepted":means(accepted),"public_same_accepted":means(base_accepted),"coverage":len(accepted)/len(records),
       "levels":dict(levels),"by_level":{k:{"model":means([x[0] for x in v]),"public":means([x[1] for x in v])} for k,v in per_level.items()},
       "paired_all":bootstrap(paired,seed),"paired_accepted":bootstrap(paired_accepted,seed+1),
       "session_wins":sum(v[0]<0 for v in groups.values()),"session_groups":len(groups),
       "worst_session_delta":max(v[0]/v[1] for v in groups.values()),
       "accepted_p95_loss":losses[math.ceil(.95*len(losses))-1] if losses else None,
       "accepted_worst_cases":[{"loss":l,"id":i,"observed_class":y,"probabilities":p,"level":k} for l,i,y,p,k in worst[:5]],
       "accepted_calibration":[{"bin":k,"n":v[0],"confidence":v[1]/v[0],"accuracy":v[2]/v[0]} for k,v in sorted(calibration.items())]}

def selftest():
    prior_selftest()
    d={"street":"flop","position":"BTN","active_count":2,"opponents":[{"position":"BB","effective_behind_bb":50}],
       "public_prefix":[["BTN","raise",2.5],["BB","call",1.5],["board",["Ah","7h","2c"]],["BB","check",0]],
       "pot_committed_bb":5.5,"call_bb":0,"hole":["Kh","Qh"],"board":["Ah","7h","2c"],
       "legal_mask":[False,True,True]}
    k=keys_for(d)
    need(k==keys_for(dict(d,action="fold",amount_bb=99,opponent_hole=["As","Ad"],future_board=["Ts","Jc"])),"private or label leakage")
    r=Row("id","h","s","a",1,tuple(d["legal_mask"]),k)
    t=train([r]);s,b,ps=predictions(t,r,True)
    need(all(p[0]==0 for p in (s,b,*(x[0] for x in ps))),"unavailable action not masked")
    need(choose(b,ps,{"card0":10})==("abstain",b),"sparse support accepted")
    need(choose(b,[(b,50)]*5,{"card0":10,"combined1":30})[0]=="combined1","backoff order")

def main():
    report={"seed":SEED,"errors":[],"outer_folds":OUTER,"inner_folds":INNER,"alpha":ALPHA,"minimum_grid":MINIMUMS,
       "limitations":["Previously inspected corpus: nested internal validation, not external confirmation.",
          "Shared participants and overlapping outer training sets limit session-bootstrap interpretation.",
          "Three observed action classes, independently masked by PokerKit; no sizing or EV prediction.",
          "Public-only baseline includes position, betting pressure, pot odds, approximate SPR and board texture.",
          "Fixed smoothing and conservative gate grid; thresholds selected on inner held-out groups only.",
          "Each stage compared incrementally with current fallback on identical queries; no formal multiplicity correction.",
          "Participant concentration uses pseudonyms, not verified identities; no tournament applicability.",
          "Model probabilities are shrinkage estimates, not empirical frequencies; evidence examples are traceable training observations."]}
    start=time.monotonic()
    try:
        selftest();report["selftest"]="pass"
        con=sqlite3.connect(DB)
        need(con.execute("PRAGMA integrity_check").fetchone()[0]=="ok","source integrity")
        need(con.execute("SELECT count(DISTINCT source_path) FROM decisions").fetchone()[0]==10000,"source hands incomplete")
        buckets=C.defaultdict(list);masks=C.Counter()
        for id,h,s,c,street,js,action in con.execute("SELECT id,source_path,session,cohort,street,state_json,action FROM decisions ORDER BY id"):
            d=json.loads(js)
            need("action" not in d and "amount_bb" not in d,"label leakage")
            mask=tuple(d["legal_mask"]);y=action_class(action)
            need(mask[y],"illegal observed action")
            masks["".join(str(int(x)) for x in mask)]+=1
            buckets[(c,street)].append(Row(id,h,base_session(s),d["actor"],y,mask,keys_for(d)))
        con.close()
        report["input_decisions"]=sum(map(len,buckets.values()))
        need(report["input_decisions"]==91356 and len(buckets)==8,"unexpected input")
        report["legal_mask_counts"]=dict(masks);report["results"]={}
        for bi,((cohort,street),rows) in enumerate(sorted(buckets.items())):
            human=cohort=="human_candidate"
            parts=grouped(rows,OUTER,SEED)
            records=[];fold_reports=[];seen=set();examples=[]
            for fi,te in enumerate(parts):
                tr=list(I.chain.from_iterable(p for j,p in enumerate(parts) if j!=fi))
                disjoint(tr,te)
                inner_parts=grouped(tr,INNER,SEED+fi+1)
                inner=[]
                for ii,va in enumerate(inner_parts):
                    fit=list(I.chain.from_iterable(p for j,p in enumerate(inner_parts) if j!=ii))
                    disjoint(fit,va);disjoint(fit,te);disjoint(va,te)
                    tab=train(fit);inner.extend(prepare(tab,va,human));del tab
                need(len(inner)==len(tr),"inner coverage mismatch")
                policy,trials=tune(inner);del inner
                tab=train(tr)
                fold_records=[]
                for r,s,b,ps in prepare(tab,te,human):
                    need(r.id not in seen,"duplicate outer prediction");seen.add(r.id)
                    name,p=choose(b,ps,policy)
                    fold_records.append((r,s,b,p,name))
                    if name!="abstain" and not any(e["fold"]==fi and e["level"]==name for e in examples):
                        node=tab[r.keys[name]]
                        examples.append({"fold":fi,"query_id":r.id,"level":name,"model_probabilities":p,
                          "direct_node_decisions":sum(node.y),"direct_node_hands":len(node.hands),
                          "direct_node_sessions":len(node.sessions),"direct_node_actor_pseudonyms":len(node.actors),
                          "direct_node_action_counts":node.y,"training_examples":list(node.examples.values())})
                del tab
                records.extend(fold_records)
                m=metrics(fold_records,SEED+bi*100+fi*2)
                fold_reports.append({"fold":fi,"train_groups":sorted({r.session for r in tr}),"test_groups":sorted({r.session for r in te}),
                    "policy":policy,"inner_trials":trials,"test_summary":{k:m[k] for k in ("n","coverage","public_baseline","hybrid","paired_all","levels")}})
            need(len(seen)==len(rows),"outer coverage mismatch")
            report["results"][cohort+":"+street]={"aggregate":metrics(records,SEED+bi*100+50),
                   "folds":fold_reports,"evidence_examples":examples}
            print("Finished "+cohort+":"+street,flush=True)
    except Exception as e:
        report["errors"].append(repr(e))
    report["seconds"]=time.monotonic()-start
    REPORT.write_text(json.dumps(report,indent=2)+"\n")
    compact={k:v for k,v in report.items() if k!="results"}
    compact["results"]={k:{"aggregate":v["aggregate"],"fold_policies":[f["policy"] for f in v["folds"]],
         "fold_test_summary":[f["test_summary"] for f in v["folds"]]} for k,v in report.get("results",{}).items()}
    print(json.dumps(compact,indent=2),flush=True)
    return int(bool(report["errors"]))

if __name__=="__main__":
    raise SystemExit(main())
