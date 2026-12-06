#!/usr/bin/env python3
"""Offline compact reference format v1; engineering prototype, not a deployed policy."""
import collections as C
import hashlib
import json
import math
import random
import re
import sqlite3
import time
import zlib
from pathlib import Path
from audit_pluribus_full import DB, need, REVISION, POSITIONS
from probe_pluribus_cohort import UPSTREAM
from audit_pluribus_prediction import action_class
from audit_pluribus_matching import base_session
from audit_pluribus_backoff import Row, keys_for, train, predictions, choose, STAGES
from audit_pluribus_calibration import alternative, transform, mix, uniform
from audit_pluribus_evidence import build_bits, candidates, GRID, names_for

OUT=Path("pluribus-compact-v1.sqlite")
REPORT=Path("pluribus-compact-report.json")
SCHEMA=1
SEED=20261208
ACTIONS=("fold","check","call","bet","raise")
FIELDS=("street","position","hole","board","active_count","pot_committed_bb","call_bb","behind_bb","opponents","public_prefix","legal_mask")
OPP_FIELDS=("position","behind_bb","street_committed_bb","effective_behind_bb")
CARD=re.compile(r"[2-9TJQKA][cdhs]")
STREETS=("preflop","flop","turn","river")
NAMES=("base","public0","public1","public_board",*STAGES)
PROFILES={
    "human_candidate:preflop":({"card0":10,"combined0":10,"combined1":10,"exact_line":10},"p008",.01),
    "human_candidate:flop":({"combined0":10,"combined1":10},"skip_identical",.01),
    "human_candidate:turn":({"card0":10,"card1":10,"combined0":30},"disjoint",.01),
    "human_candidate:river":({"card0":10,"card1":10,"combined0":50},"disjoint",.003),
}
# PROFILES are explicit engineering fixtures only; not freshly validated
# production thresholds. All nine candidate estimators are parity-tested.
DDL="""
PRAGMA user_version=1;
CREATE TABLE meta(k TEXT PRIMARY KEY,v TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE partition(id INTEGER PRIMARY KEY,cohort TEXT NOT NULL,street TEXT NOT NULL,n INTEGER NOT NULL,UNIQUE(cohort,street));
CREATE TABLE hand(id INTEGER PRIMARY KEY,source_path TEXT UNIQUE NOT NULL,session_group TEXT NOT NULL);
CREATE TABLE actor(id INTEGER PRIMARY KEY,pseudonym TEXT UNIQUE NOT NULL);
CREATE TABLE decision(partition_id INTEGER NOT NULL,ordinal INTEGER NOT NULL,hand_id INTEGER NOT NULL,
 action_index INTEGER NOT NULL,actor_id INTEGER NOT NULL,action INTEGER NOT NULL,amount_bb REAL NOT NULL,
 PRIMARY KEY(partition_id,ordinal),FOREIGN KEY(partition_id) REFERENCES partition(id),
 FOREIGN KEY(hand_id) REFERENCES hand(id),FOREIGN KEY(actor_id) REFERENCES actor(id)) WITHOUT ROWID;
CREATE TABLE node(partition_id INTEGER NOT NULL,name INTEGER NOT NULL,key BLOB NOT NULL,
 fold_n INTEGER NOT NULL,passive_n INTEGER NOT NULL,aggressive_n INTEGER NOT NULL,
 hands INTEGER NOT NULL,sessions INTEGER NOT NULL,actors INTEGER NOT NULL,
 max_session_n INTEGER NOT NULL,max_actor_n INTEGER NOT NULL,eligible INTEGER NOT NULL,
 postings BLOB NOT NULL, PRIMARY KEY(partition_id,name,key),
 FOREIGN KEY(partition_id) REFERENCES partition(id)) WITHOUT ROWID;
"""

def project(d):
    return {k:d[k] for k in FIELDS}

def number(v):
    return type(v) in (int,float) and math.isfinite(v) and v>=0

def canonical_state(d):
    """Strict live-state boundary. Context/scope approval belongs to caller adapter."""
    need(set(d)==set(FIELDS),"unexpected or missing state field")
    need(d["street"] in STREETS and d["position"] in POSITIONS,"invalid street/position")
    h,b=d["hole"],d["board"]
    need(type(h) is list and type(b) is list and len(h)==2 and len(b)==(0,3,4,5)[STREETS.index(d["street"])],"card count")
    need(all(isinstance(x,str) and CARD.fullmatch(x) for x in h+b) and len(set(h+b))==len(h+b),"invalid or duplicate cards")
    for k in ("pot_committed_bb","call_bb","behind_bb"):need(number(d[k]),"invalid amount")
    need(d["behind_bb"]>0 and d["call_bb"]<=d["behind_bb"],"invalid actor stack")
    opp=d["opponents"]
    need(type(opp) is list and type(d["active_count"]) is int and 2<=d["active_count"]<=6 and len(opp)==d["active_count"]-1,"active count")
    pos={d["position"]}
    for o in opp:
        need(set(o)==set(OPP_FIELDS),"unexpected opponent field")
        need(o["position"] in POSITIONS and o["position"] not in pos,"invalid opponent position")
        pos.add(o["position"])
        need(all(number(o[k]) for k in OPP_FIELDS[1:]),"invalid opponent amount")
        need(math.isclose(o["effective_behind_bb"],min(d["behind_bb"],o["behind_bb"]),abs_tol=1e-8,rel_tol=0),"effective stack")
    prefix=d["public_prefix"];board=[]
    need(type(prefix) is list,"invalid prefix")
    for a in prefix:
        need(type(a) is list and len(a) in (2,3),"invalid prefix action")
        if a[0]=="board":
            need(len(a)==2 and type(a[1]) is list and len(a[1])==(3 if not board else 1),"invalid board event")
            board.extend(a[1])
        else:
            need(len(a)==3 and a[0] in POSITIONS and a[1] in ACTIONS and number(a[2]),"invalid public action")
    need(board==b,"public board inconsistent")
    mask=d["legal_mask"]
    need(type(mask) is list and len(mask)==3 and all(type(x) is bool for x in mask) and any(mask),"invalid legal mask")
    return keys_for(d)

def key_bytes(k):
    # JSON array encoding of nested tuples (UTF-8, no whitespace).
    # Complete key retained: no truncated hash collision risk.
    return json.dumps(k,separators=(",",":"),ensure_ascii=True,allow_nan=False).encode("ascii")

def pack(ids):
    last=-1;buf=bytearray()
    for i in ids:
        need(i>last,"nonincreasing posting")
        d=i-last
        while d>=128:buf.append((d&127)|128);d>>=7
        buf.append(d);last=i
    return zlib.compress(bytes(buf),6)

def unpack(blob,limit,expected):
    # Bounded decode: <= 5 bytes per ordinal for this schema.
    need(0<=expected<=limit and 0<=limit<2**31,"posting bound")
    z=zlib.decompressobj();raw=z.decompress(blob,expected*5+1)
    need(z.eof and not z.unconsumed_tail and not z.unused_data and len(raw)<=expected*5,"bad compressed posting")
    out=[];last=-1;v=0;shift=0
    for b in raw:
        v|=(b&127)<<shift
        if b&128:
            shift+=7;need(shift<35,"posting varint overflow");continue
        need(v>0,"zero posting delta")
        last+=v;need(last<limit,"posting out of bounds")
        out.append(last);need(len(out)<=expected,"posting count overflow");v=0;shift=0
    need(not shift and len(out)==expected,"posting count mismatch")
    return out

def node_tuple(n,human):
    return (*n.y,len(n.hands),len(n.sessions),len(n.actors),max(n.sessions.values()),max(n.actors.values()),int(n.eligible(10,human)))

class Lookup:
    def __init__(self,db,pid,n):
        self.db=db;self.pid=pid;self.n=n
        self.labels=None
    def load(self,keys):
        result={}
        for name,k in keys.items():
            row=self.db.execute("SELECT fold_n,passive_n,aggressive_n,hands,sessions,actors,max_session_n,max_actor_n,eligible,postings FROM node WHERE partition_id=? AND name=? AND key=?",
                 (self.pid,NAMES.index(name),key_bytes(k))).fetchone()
            if row is not None:result[name]=row
        return result
    def classes(self):
        if self.labels is None:
            rows=self.db.execute("SELECT ordinal,action FROM decision WHERE partition_id=? ORDER BY ordinal",(self.pid,))
            self.labels=[]
            for i,a in rows:
                need(i==len(self.labels),"decision ordinal gap")
                self.labels.append(action_class(ACTIONS[a]))
            need(len(self.labels)==self.n,"decision count")
        return self.labels
    def ids(self,row):return unpack(row[-1],self.n,sum(row[:3]))
    def provenance(self,ids,limit=3):
        out=[]
        for i in ids[:limit]:
            p,ix,actor,a,amt=self.db.execute("SELECT h.source_path,d.action_index,a.pseudonym,d.action,d.amount_bb FROM decision d JOIN hand h ON h.id=d.hand_id JOIN actor a ON a.id=d.actor_id WHERE d.partition_id=? AND d.ordinal=?",(self.pid,i)).fetchone()
            out.append({"decision_id":p+"#"+str(ix),"source_path":p,"actor":actor,"action":ACTIONS[a],"amount_bb":amt})
        return out

def posterior(y,p,a):
    n=sum(y);return tuple((v+a*q)/(n+a) for v,q in zip(y,p))

def raw_lookup(nodes,mask,prior=0.):
    def upd(name,p,a=20):
        if name not in nodes:return p
        return posterior(nodes[name][:3],p,a)
    p=upd("base",uniform(mask),3);simple=p
    for n in ("public0","public1","public_board"):p=upd(n,mix(p,mask,prior))
    baseline=p;out=[]
    for chain in (("card0","card1"),("combined0","combined1","exact_line")):
        p=baseline
        for n in chain:
            p=upd(n,mix(p,mask,prior))
            s=nodes.get(n)
            out.append((p,s[3] if s and s[8] else 0))
    return simple,baseline,out

def select_level(ps,policy):
    level="abstain"
    for name,(_,support) in zip(STAGES,ps):
        if name in policy and support>=policy[name]:level=name
    return level

def all_estimators(lookup,nodes,mask,level):
    # Independent implementation uses sorted posting ordinals and set operations,
    # rather than research bitsets. Decode only path nodes.
    seq=[(n,set(lookup.ids(nodes[n]))) for n in names_for(level) if n in nodes]
    need(bool(seq),"missing path")
    labels=lookup.classes()
    def counts(ids):
        c=C.Counter(labels[i] for i in ids);return tuple(c[j] for j in range(3))
    direct=counts(seq[-1][1]);seen=set();unique=[]
    for name,ids in seq:
        key=frozenset(ids)
        if key not in seen:seen.add(key);unique.append((name,counts(ids)))
    later=set();shells=[]
    for name,ids in reversed(seq):
        shell=ids-later;later.update(ids)
        if shell:shells.append((name,counts(shell)))
    shells.reverse()
    need(sum(sum(y) for _,y in shells)==len(later),"shell partition")
    comp=counts(later-seq[-1][1]);u=uniform(mask);out=[]
    for m,a,e in GRID:
        if m=="single_uniform":p=posterior(direct,u,a)
        elif m=="complement":p=posterior(direct,posterior(comp,u,3),a)
        else:
            p=u
            for n,y in unique if m=="skip_identical" else shells:p=posterior(y,p,3 if n=="base" else a)
        out.append(mix(p,mask,e))
    return out

def close(a,b):
    need(len(a)==len(b) and max(abs(x-y) for x,y in zip(a,b))<=1e-12,"probability parity")

def selftest():
    for ids in ([],[0],[0,127,128,10000],[2,5,100,100000]):
        need(unpack(pack(ids),100001,len(ids))==ids,"posting roundtrip")
    for blob,n in ((pack([0,5]),1),(pack([100]),1),(pack([1])+b"junk",1)):
        try:unpack(blob,10,n)
        except (ValueError,zlib.error):pass
        else:raise ValueError("corrupt posting accepted")
    d={"street":"flop","position":"BTN","active_count":2,"opponents":[{"position":"BB","behind_bb":50,"street_committed_bb":0,"effective_behind_bb":50}],
       "public_prefix":[["BTN","raise",2.5],["BB","call",1.5],["board",["Ah","7h","2c"]],["BB","check",0]],
       "pot_committed_bb":5.5,"call_bb":0,"behind_bb":50,"hole":["Kh","Qh"],"board":["Ah","7h","2c"],"legal_mask":[False,True,True]}
    canonical_state(d)
    for bad in (dict(d,action="fold"),dict(d,future_board=["Ts","Jc"]),dict(d,opponents=[dict(d["opponents"][0],hole=["As","Ad"])]),dict(d,board=["Ah","7h","3c"])):
        try:canonical_state(bad)
        except ValueError:pass
        else:raise ValueError("forbidden/malformed live state accepted")

def main():
    report={"schema":SCHEMA,"seed":SEED,"errors":[],"profiles_are_fixtures":True,"profiles":PROFILES,
      "limitations":["Engineering parity only; full-corpus queries may be in sample and do not estimate prediction quality.",
        "Canonical feature extraction is shared with Python research; independent C++ feature parity is outstanding.",
        "Compact lookup independently decodes postings and computes estimators; no Android latency claim.",
        "Historical decision IDs and action labels retained; full raw snapshots not shipped. Original source required for replay.",
        "Scope six-max 100BB no-ante cash against Pluribus; production scope gate and live adapter not implemented.",
        "Prototype profiles are not final fitted production policies. No sizing or optimal-play recommendation.",
        "Strict allowed-field validation is not proof of correct caller chronology or live information isolation."]}
    start=time.monotonic()
    try:
        selftest();report["selftest"]="pass"
        src=sqlite3.connect(DB)
        need(src.execute("PRAGMA integrity_check").fetchone()[0]=="ok","source integrity")
        need(src.execute("SELECT count(*) FROM decisions").fetchone()[0]==91356,"source count")
        if OUT.exists():OUT.unlink()
        db=sqlite3.connect(OUT);db.execute("PRAGMA foreign_keys=ON");db.executescript(DDL)
        meta={"schema":SCHEMA,"dataset_revision":REVISION,"upstream_revision":UPSTREAM,"upstream_repository":"uoftcprg/phh-dataset",
              "key_encoding":"ascii JSON arrays, compact separators; exact BLOB equality","posting_encoding":"zlib level 6 of positive delta unsigned LEB128, initial previous=-1, zero-based partition ordinals",
              "node_names":NAMES,"actions":ACTIONS,"classes":["fold","passive","aggressive"],"query_fields":FIELDS,"opponent_fields":OPP_FIELDS,
              "scope":"6-max 100BB no-ante cash, exactly one Pluribus","profiles_status":"engineering fixtures only","profiles":PROFILES}
        db.executemany("INSERT INTO meta VALUES (?,?)",[(k,json.dumps(v,separators=(",",":"))) for k,v in meta.items()])
        paths=src.execute("SELECT DISTINCT source_path,session FROM decisions ORDER BY source_path").fetchall()
        need(len(paths)==10000,"source hand count")
        hands={p:i for i,(p,s) in enumerate(paths,1)}
        db.executemany("INSERT INTO hand VALUES (?,?,?)",[(hands[p],p,base_session(s)) for p,s in paths])
        actors={};report["partitions"]={};total=0
        pairs=src.execute("SELECT DISTINCT cohort,street FROM decisions ORDER BY cohort,street").fetchall()
        need(len(pairs)==8,"partition count")
        for pid,(cohort,street) in enumerate(pairs,1):
            t=time.monotonic();human=cohort=="human_candidate";rows=[];states=[];provs=[]
            postings=C.defaultdict(list)
            for i,(id,p,s,js,a,amt) in enumerate(src.execute("SELECT id,source_path,session,state_json,action,amount_bb FROM decisions WHERE cohort=? AND street=? ORDER BY id",(cohort,street))):
                d=json.loads(js);state=project(d);k=canonical_state(state)
                need("action" not in d and "amount_bb" not in d and state["legal_mask"][action_class(a)],"source information boundary")
                ix=d["index"];need(id==p+"#"+str(ix),"source ID mismatch")
                actor=d["actor"]
                if actor not in actors:
                    actors[actor]=len(actors)+1;db.execute("INSERT INTO actor VALUES (?,?)",(actors[actor],actor))
                rows.append(Row(id,p,base_session(s),actor,action_class(a),tuple(state["legal_mask"]),k))
                states.append(state)
                provs.append((pid,i,hands[p],ix,actors[actor],ACTIONS.index(a),amt))
                for name,key in k.items():postings[(name,key)].append(i)
            n=len(rows);total+=n
            db.execute("INSERT INTO partition VALUES (?,?,?,?)",(pid,cohort,street,n))
            db.executemany("INSERT INTO decision VALUES (?,?,?,?,?,?,?)",provs)
            tab=train(rows);bits,classes=build_bits(rows,tab)
            need(len(postings)==len(tab),"node count mismatch")
            posting_bytes=0;key_total=0;memberships=0
            for (name,k),ids in postings.items():
                blob=pack(ids);key=key_bytes(k);nt=node_tuple(tab[k],human)
                db.execute("INSERT INTO node VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)",(pid,NAMES.index(name),key,*nt,blob))
                posting_bytes+=len(blob);key_total+=len(key);memberships+=len(ids)
            db.commit()
            persisted=db.execute("SELECT h.source_path,d.action_index,a.pseudonym,d.action,d.amount_bb FROM decision d JOIN hand h ON h.id=d.hand_id JOIN actor a ON a.id=d.actor_id WHERE d.partition_id=? ORDER BY d.ordinal",(pid,))
            checked=0
            for i,(p,ix,actor,a,amt) in enumerate(persisted):
                need(p+"#"+str(ix)==rows[i].id and actor==rows[i].actor and a==provs[i][5] and amt==provs[i][6],"complete provenance roundtrip")
                checked+=1
            need(checked==n,"incomplete provenance roundtrip")
            # Verify all stored node memberships against separately generated research bitsets.
            verified=0
            for name,key,*nt,blob in db.execute("SELECT name,key,fold_n,passive_n,aggressive_n,hands,sessions,actors,max_session_n,max_actor_n,eligible,postings FROM node WHERE partition_id=?",(pid,)):
                # Key decoding returns lists; convert recursively to tuples.
                def tup(x):return tuple(tup(y) for y in x) if isinstance(x,list) else x
                k=tup(json.loads(key))
                need(tuple(nt)==node_tuple(tab[k],human),"stored node count/diversity mismatch")
                ids=unpack(blob,n,sum(nt[:3]));buf=bytearray((ids[-1]//8+1) if ids else 0)
                for i in ids:buf[i//8]|=1<<(i%8)
                need(int.from_bytes(buf,"little")==bits[k],"stored exact evidence membership mismatch")
                verified+=1
            need(verified==len(tab),"incomplete node verification")
            lookup=Lookup(db,pid,n);rng=random.Random(SEED+pid)
            sample=rng.sample(range(n),min(100,n));timings=[];full_times=[];comparisons=0;provenance_checks=0
            profile_checks=0
            for i in sample:
                r=rows[i];state=states[i]
                tick=time.perf_counter();keys=canonical_state(state);found=lookup.load(keys);p=raw_lookup(found,r.mask)
                timings.append((time.perf_counter()-tick)*1000)
                expected=predictions(tab,r,human)
                close(p[0],expected[0]);close(p[1],expected[1]);comparisons+=2
                for (a,sa),(b,sb) in zip(p[2],expected[2]):
                    close(a,b);need(sa==sb,"support parity");comparisons+=1
                for prior in (.01,.05,.15):
                    actual=raw_lookup(found,r.mask,prior);exp=alternative(tab,r,prior)
                    close(actual[1],exp[0]);comparisons+=1
                    for (a,_),b in zip(actual[2],exp[1]):close(a,b);comparisons+=1
                profile=PROFILES.get(cohort+":"+street)
                if profile:
                    policy,method,e=profile
                    actual_level=select_level(p[2],policy)
                    expected_level,expected_p=choose(expected[1],expected[2],policy)
                    need(actual_level==expected_level,"fixture backoff parity")
                    if actual_level!="abstain":
                        j=STAGES.index(actual_level)
                        if method=="p008":
                            q=mix(p[2][j][0],r.mask,e);qref=mix(expected_p,r.mask,e)
                        else:
                            idx=GRID.index((method,20,e))
                            q=all_estimators(lookup,found,r.mask,actual_level)[idx]
                            qref=candidates(bits,classes,r,actual_level)[0][idx]
                        close(q,qref)
                        need(abs(sum(q)-1)<1e-8 and all((v>0)==m for v,m in zip(q,r.mask)) and min(v for v,m in zip(q,r.mask) if m)>=.001-1e-12,"fixture legal mask/floor")
                    profile_checks+=1
                # Every available terminal stage, even if not selected by fixture.
                for level in STAGES:
                    if level not in found:continue
                    tick=time.perf_counter();actual=all_estimators(lookup,found,r.mask,level)
                    full_times.append((time.perf_counter()-tick)*1000)
                    exp,_,_=candidates(bits,classes,r,level)
                    for a,b in zip(actual,exp):close(a,b);comparisons+=1
                    ids=lookup.ids(found[level]);examples=lookup.provenance(ids)
                    for j,e in zip(ids,examples):
                        need(e["decision_id"]==rows[j].id and action_class(e["action"])==rows[j].y and e["actor"]==rows[j].actor,"provenance mismatch")
                        provenance_checks+=1
            def latency(v):
                v=sorted(v)
                return {"p50":v[math.ceil(.5*len(v))-1],"p95":v[math.ceil(.95*len(v))-1]} if v else {}
            report["partitions"][cohort+":"+street]={"decisions":n,"nodes":verified,"memberships":memberships,
                "posting_payload_bytes":posting_bytes,"key_payload_bytes":key_total,"queries":len(sample),
                "probability_vectors_checked":comparisons,"provenance_examples_checked":provenance_checks,"all_provenance_rows_checked":checked,"fixture_policy_checks":profile_checks,
                "python_key_and_index_lookup_ms":latency(timings),"python_all_nine_estimators_ms":latency(full_times),
                "seconds":time.monotonic()-t}
            print("Finished "+cohort+":"+street,flush=True)
            del rows,states,provs,postings,tab,bits,classes,lookup
        need(total==91356,"incomplete corpus")
        need(db.execute("SELECT count(*) FROM decision").fetchone()[0]==total,"decision count")
        need(not db.execute("PRAGMA foreign_key_check").fetchone(),"foreign key violation")
        need(db.execute("PRAGMA integrity_check").fetchone()[0]=="ok","compact integrity")
        db.execute("VACUUM");db.close();src.close()
        report["database_integrity"]="ok";report["database_bytes"]=OUT.stat().st_size
        report["original_database_bytes"]=DB.stat().st_size
        digest=hashlib.sha256()
        with OUT.open("rb") as f:
            for chunk in iter(lambda:f.read(1024*1024),b""):digest.update(chunk)
        report["sha256"]=digest.hexdigest()
        report["nodes"]=sum(v["nodes"] for v in report["partitions"].values())
        report["probability_vectors_checked"]=sum(v["probability_vectors_checked"] for v in report["partitions"].values())
    except Exception as e:
        report["errors"].append(repr(e))
    report["seconds"]=time.monotonic()-start
    REPORT.write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2),flush=True)
    return int(bool(report["errors"]))

if __name__=="__main__":
    raise SystemExit(main())
