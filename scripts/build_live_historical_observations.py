#!/usr/bin/env python3
"""Build a descriptive cross-format observation index, NOT a new calibrated model.
Run with PYTHONPATH set to pinned HIST-P1-004 scripts, after corpus verification.
The observed action is a display label only and never participates in matching.
"""
import collections as C
import hashlib
import json
import random
import sqlite3
import sys
import zlib
from pathlib import Path
from build_pluribus_compact import project, canonical_state, DB, need
from build_pluribus_binary import encode
from audit_pluribus_matching import base_session

out=Path(sys.argv[1]).resolve();out.mkdir(parents=True,exist_ok=True)
file=out/"pluribus-live-observations.sqlite"
if file.exists():file.unlink()
db=sqlite3.connect(file);src=sqlite3.connect(DB)
db.executescript("""
PRAGMA user_version=1;
CREATE TABLE meta(k TEXT PRIMARY KEY,v TEXT NOT NULL);
CREATE TABLE observation(id TEXT PRIMARY KEY,hand TEXT NOT NULL,session TEXT NOT NULL,actor TEXT NOT NULL,
 street TEXT NOT NULL,hole_class TEXT NOT NULL,position TEXT NOT NULL,active_count INTEGER NOT NULL,
 detailed BLOB NOT NULL, exact_line BLOB NOT NULL,state BLOB NOT NULL,action TEXT NOT NULL,paid REAL NOT NULL);
""")
def hole_class(d):
    r="23456789TJQKA"
    a,b=sorted(d["hole"],key=lambda x:r.index(x[0]),reverse=True)
    return a[0]+b[0]+("" if a[0]==b[0] else "s" if a[1]==b[1] else "o")
def compact(d):
    # Matching ignores the legal-mask dimension ONLY for descriptive comparisons.
    # An observed cash action can differ from the live legal set; it is NOT advice.
    x={**d,"legal_mask":[True]*3}
    k=canonical_state(x)
    return encode(k["combined1"]),encode(k["exact_line"])
def comparable(a,b):
    if (a["street"],hole_class(a),a["position"],a["active_count"])!=(b["street"],hole_class(b),b["position"],b["active_count"]):return False
    if compact(a)[0]!=compact(b)[0]:return False
    aa={o["position"]:o for o in a["opponents"]};bb={o["position"]:o for o in b["opponents"]}
    if aa.keys()!=bb.keys():return False
    def close(x,y):return max(x,y)<=1.25*min(x,y)+1e-9
    return (all(close(a[k],b[k]) for k in ("pot_committed_bb","call_bb","behind_bb")) and
            all(close(aa[p][k],bb[p][k]) for p in aa for k in ("effective_behind_bb","street_committed_bb")))
counts=C.Counter();sample={}
rng=random.Random(20261212);seen=C.Counter()
for id,h,s,js,action,amount in src.execute("SELECT id,source_path,session,state_json,action,amount_bb FROM decisions WHERE cohort='human_candidate' ORDER BY id"):
    d=json.loads(js);x=project(d);k,e=compact(x)
    blob=zlib.compress(json.dumps(x,separators=(",",":")).encode(),6)
    db.execute("INSERT INTO observation VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)",(id,h,base_session(s),d["actor"],x["street"],hole_class(x),x["position"],x["active_count"],k,e,blob,action,amount))
    st=x["street"];counts[st]+=1;seen[st]+=1
    # Reservoir selection is independent of historical action and match count.
    a=sample.setdefault(st,[])
    if len(a)<60:a.append((id,x))
    else:
        j=rng.randrange(seen[st])
        if j<60:a[j]=(id,x)
need(dict(counts)=={"preflop":51401,"flop":11760,"turn":7681,"river":5345},"human index counts")
db.execute("CREATE INDEX lookup ON observation(street,hole_class,position,active_count,detailed)")
db.execute("INSERT INTO meta VALUES('corpus','pluribus-human-100bb-six-max-v1')")
db.execute("INSERT INTO meta VALUES('source_revision','e47fbd5816372360bade4de5d712346fe1bb70f6')")
db.commit();need(db.execute("PRAGMA integrity_check").fetchone()[0]=="ok","integrity");db.execute("VACUUM")
# Python independently computes all eligible IDs and exact-line subset, excluding
# the source hand in diagnostic queries so self matches cannot hide low coverage.
report={"counts":dict(counts),"diagnostic":{}}
with (out/"live-observation-golden.jsonl").open("w") as gold:
    for st,rows in sample.items():
        nonzero=0;exact=0;tot=0
        for source,d in rows:
            k,e=compact(d);h=source.rsplit("#",1)[0]
            rr=db.execute("SELECT id,hand,exact_line,state FROM observation WHERE street=? AND hole_class=? AND position=? AND active_count=? AND detailed=? ORDER BY id",(st,hole_class(d),d["position"],d["active_count"],k))
            matches=[];strict=[]
            for id,hand,ex,blob in rr:
                if hand==h:continue
                other=json.loads(zlib.decompress(blob))
                if comparable(d,other):
                    matches.append(id)
                    if ex==e:strict.append(id)
            print(json.dumps({"state":d,"exclude_hand":h,"matches":matches,"exact_line":strict},separators=(",",":")), file=gold)
            nonzero+=bool(matches);exact+=bool(strict);tot+=len(matches)
        report["diagnostic"][st]={"queries":len(rows),"nonzero":nonzero,"exact_line_nonzero":exact,"total_matches":tot}
# Independent public transaction fixture generator, from original source
# prefix and known forced bets. It never uses opponents' hole cards.
positions=["SB","BB","UTG","HJ","CO","BTN"]
actions={"fold":1,"check":2,"call":3,"bet":4,"raise":5}
street_index={"preflop":0,"flop":1,"turn":2,"river":3}
def code(c):return "dhsc".index(c[1])*13+"23456789TJQKA".index(c[0])
def typed(d):
    bb=10000
    def chips(x):
        y=round(x*bb)
        if abs(x-y/bb)>1e-9:raise ValueError("noninteger chip unit")
        return y
    cash=[100*bb]*6;bet=[bb//2,bb,0,0,0,0];pot=sum(bet);live=[True]*6
    cash=[c-b for c,b in zip(cash,bet)];street=0;journal=[]
    for a in d["public_prefix"]:
        if a[0]=="board":street+=1;bet=[0]*6;continue
        p=positions.index(a[0]);paid=chips(a[2])
        if paid>=cash[p]:raise ValueError("all-in")
        journal.append({"seat":p,"street":street,"action":actions[a[1]],"paid":paid,"potBefore":pot,
          "highestBefore":max(bet),"committedBefore":bet[p],"stackBefore":cash[p],"players":sum(live)})
        cash[p]-=paid;bet[p]+=paid;pot+=paid
        if a[1]=="fold":live[p]=False
    hero=positions.index(d["position"])
    if min(cash)<=0 or not live[hero] or sum(live)!=d["active_count"]:raise ValueError("unsupported")
    if pot!=chips(d["pot_committed_bb"]) or cash[hero]!=chips(d["behind_bb"]) or max(bet)-bet[hero]!=chips(d["call_bb"]):raise ValueError("source geometry")
    for o in d["opponents"]:
        p=positions.index(o["position"])
        if not live[p] or cash[p]!=chips(o["behind_bb"]) or bet[p]!=chips(o["street_committed_bb"]):raise ValueError("source seat")
    # Rotate table order so hero has seat 0, as in actual GameHandler.
    seat=lambda p:(p-hero)%6
    seats=sorted([{"id":seat(p),"button":[2,3,0,0,0,1][p],"cash":cash[p],"committed":bet[p],"folded":not live[p]} for p in range(6)],key=lambda x:x["id"])
    for a in journal:a["seat"]=seat(a["seat"])
    return {"bb":bb,"street":street_index[d["street"]],"hero":0,"pot":pot,"price":chips(d["call_bb"]),"highest":max(bet),
        "raiseLegal":d["legal_mask"][2],"journalValid":True,"hole":list(map(code,d["hole"])),"board":list(map(code,d["board"])),
        "seats":seats,"actions":journal}
with (out/"live-snapshot-golden.jsonl").open("w") as gold:
    for st,rows in sample.items():
        n=0
        for id,d in rows:
            try:input=typed(d)
            except ValueError:continue
            state={**d,"legal_mask":[True,True,d["legal_mask"][2]]}
            # Query corpus including the source hand: engineering parity only.
            k,e=compact(state)
            matches=[]
            for oid,blob in db.execute("SELECT id,state FROM observation WHERE street=? AND hole_class=? AND position=? AND active_count=? AND detailed=? ORDER BY id",(st,hole_class(state),state["position"],state["active_count"],k)):
                if comparable(state,json.loads(zlib.decompress(blob))):matches.append(oid)
            need(id in matches,"source self match")
            print(json.dumps({"input":input,"state":state,"matches":matches},separators=(",",":")), file=gold)
            n+=1
            if n==12:break
        need(n==12,"insufficient replayable fixtures")
        report["diagnostic"][st]["typed_fixtures"]=n
# Check the actual serialized files before handing them to the native tests.
# Both newline framing and complete JSON object counts must round-trip.
for filename, expected_count, expected_fields in (
    ("live-observation-golden.jsonl",240,{"state","exclude_hand","matches","exact_line"}),
    ("live-snapshot-golden.jsonl",48,{"input","state","matches"}),
):
    raw=(out/filename).read_bytes()
    need(raw.endswith(bytes([10])) and raw.count(bytes([10]))==expected_count,
         filename+" invalid JSONL framing/count")
    records=[json.loads(line) for line in raw.splitlines()]
    need(len(records)==expected_count and all(type(r) is dict and set(r)==expected_fields for r in records),
         filename+" invalid JSONL records")
    print(filename,":",len(records),"JSON records round-tripped")
db.close();src.close()
report.update(database_bytes=file.stat().st_size,sha256=hashlib.sha256(file.read_bytes()).hexdigest(),
              limitations="Descriptive cross-format matching; 25% symmetric ratio tolerance is an engineering choice, not validated tournament transfer. Diagnostic queries reuse development corpus but exclude source hand.")
(out/"live-observation-report.json").write_text(json.dumps(report,indent=2)+"\n")
print(json.dumps(report,indent=2))
