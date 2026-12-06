#!/usr/bin/env python3
"""Schema v2: lossless typed tuple encoding, independent C++ test vectors."""
import collections as C
import hashlib
import json
import random
import sqlite3
import time
from pathlib import Path
from build_pluribus_compact import (OUT, DB, NAMES, STREETS, PROFILES, project, canonical_state,
    raw_lookup, Lookup, all_estimators, select_level, need, mix, GRID)
from audit_pluribus_calibration import transform

BINARY=Path("pluribus-compact-v2.sqlite")
GOLD=Path("pluribus-native-golden.jsonl")
REPORT=Path("pluribus-binary-report.json")
# Typed byte codes: 0 false, 1 true, 2 integer (zigzag unsigned LEB128),
# 3 tuple/list (length + children), 4 ASCII string (length + bytes).
# Intern common strings with distinct tokens >= 16. No hashing.
TOKENS=("base","public0","public1","public_board","card0","card1","combined0","combined1","exact_line",
        "SB","BB","UTG","HJ","CO","BTN","IP","OOP","middle","self","other","none","board","fold","check","call","bet","raise")
TOKEN={v:i+16 for i,v in enumerate(TOKENS)}

def varint(n):
    need(type(n) is int and 0<=n<2**32,"varint range")
    out=bytearray()
    while n>=128:out.append((n&127)|128);n>>=7
    out.append(n);return bytes(out)

def encode(v):
    if type(v) is bool:return bytes([int(v)])
    if type(v) is int:return b"\x02"+varint(2*v if v>=0 else -2*v-1)
    if isinstance(v,(tuple,list)):return b"\x03"+varint(len(v))+b"".join(map(encode,v))
    if type(v) is str:
        if v in TOKEN:return bytes([TOKEN[v]])
        s=v.encode("ascii");return b"\x04"+varint(len(s))+s
    raise ValueError("unsupported key value")

def decode(b):
    pos=0
    def byte():
        nonlocal pos
        need(pos<len(b),"truncated key");v=b[pos];pos+=1;return v
    def uint():
        n=0
        for i in range(5):
            x=byte();n|=(x&127)<<(7*i)
            if x<128:
                need(n<2**32 and (i==0 or x>0),"noncanonical varint");return n
        raise ValueError("varint overflow")
    def value(depth=0):
        nonlocal pos
        need(depth<32,"key nesting")
        t=byte()
        if t<2:return bool(t)
        if t==2:
            n=uint();return n//2 if n%2==0 else -(n//2)-1
        if t==3:
            n=uint();need(n<=len(b)-pos,"tuple size")
            return [value(depth+1) for _ in range(n)]
        if t==4:
            n=uint();need(n<=len(b)-pos,"string size");s=b[pos:pos+n].decode("ascii");pos+=n;return s
        need(16<=t<16+len(TOKENS),"unknown token");return TOKENS[t-16]
    v=value();need(pos==len(b) and encode(v)==b,"noncanonical key");return v

def main():
    report={"schema":2,"errors":[],"key_encoding":"typed tuple v1","tokens":TOKENS}
    start=time.monotonic()
    try:
        if BINARY.exists():BINARY.unlink()
        old=sqlite3.connect(OUT);new=sqlite3.connect(BINARY);old.backup(new)
        new.execute("PRAGMA foreign_keys=ON")
        new.execute("ALTER TABLE node RENAME TO old_node")
        ddl=old.execute("SELECT sql FROM sqlite_master WHERE name='node'").fetchone()[0]
        new.execute(ddl)
        raw_bytes=0;binary_bytes=0;count=0
        for pid,name,k,*rest in old.execute("SELECT * FROM node ORDER BY partition_id,name,key"):
            v=json.loads(k);b=encode(v)
            need(decode(b)==v,"lossless binary key")
            new.execute("INSERT INTO node VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)",(pid,name,b,*rest))
            raw_bytes+=len(k);binary_bytes+=len(b);count+=1
        new.execute("DROP TABLE old_node")
        new.execute("PRAGMA user_version=2")
        for k,v in (("schema",2),("key_encoding","typed tuple v1"),("key_tokens",TOKENS)):
            new.execute("INSERT OR REPLACE INTO meta VALUES (?,?)",(k,json.dumps(v,separators=(",",":"))))
        new.commit();need(new.execute("PRAGMA integrity_check").fetchone()[0]=="ok","binary integrity")
        need(not new.execute("PRAGMA foreign_key_check").fetchone(),"foreign key violation")
        need(new.execute("SELECT count(*) FROM node").fetchone()[0]==count,"node count mismatch")
        new.execute("VACUUM");new.close()
        report.update(nodes=count,old_key_bytes=raw_bytes,binary_key_bytes=binary_bytes,old_database_bytes=OUT.stat().st_size,
                      binary_database_bytes=BINARY.stat().st_size)
        src=sqlite3.connect(DB);rng=random.Random(20261209);nvec=0
        with GOLD.open("w") as out:
            for pid,cohort,street,n in old.execute("SELECT * FROM partition ORDER BY id"):
                lookup=Lookup(old,pid,n)
                rows=src.execute("SELECT id,state_json FROM decisions WHERE cohort=? AND street=? ORDER BY id",(cohort,street)).fetchall()
                # 150 uniform queries per partition, plus explicit suit permuted
                # variants of first 10; source labels never enter native request.
                for j,i in enumerate(rng.sample(range(n),min(n,150))):
                    id,js=rows[i];d=project(json.loads(js))
                    versions=[d]
                    if j<10:
                        x=json.loads(json.dumps(d));m=dict(zip("cdhs","hscd"))
                        tr=lambda c:c[0]+m[c[1]]
                        x["hole"]=list(map(tr,x["hole"]));x["board"]=list(map(tr,x["board"]))
                        for a in x["public_prefix"]:
                            if a[0]=="board":a[1]=list(map(tr,a[1]))
                        need(canonical_state(x)==canonical_state(d),"suit invariance")
                        versions.append(x)
                    k=canonical_state(d);nodes=lookup.load(k);raw=raw_lookup(nodes,tuple(d["legal_mask"]))
                    expected={"keys":[encode(k[name]).hex() for name in NAMES],
                      "nodes":[list(nodes[name][:-1]) if name in nodes else None for name in NAMES],
                      "simple":raw[0],"baseline":raw[1],"stages":raw[2],"estimators":{},"examples":{}}
                    for level in NAMES[4:]:
                        if level in nodes:
                            expected["estimators"][level]=all_estimators(lookup,nodes,tuple(d["legal_mask"]),level)
                            expected["examples"][level]=lookup.provenance(lookup.ids(nodes[level]))
                    profile=PROFILES.get(cohort+":"+street)
                    if profile:
                        policy,method,e=profile;level=select_level(raw[2],policy)
                        q=None
                        if level!="abstain":
                            q=mix(raw[2][NAMES[4:].index(level)][0],tuple(d["legal_mask"]),e) if method=="p008" else expected["estimators"][level][GRID.index((method,20,e))]
                        expected["fixture"]={"level":level,"probabilities":q}
                    for x in versions:
                        out.write(json.dumps({"partition":pid,"cohort":cohort,"state":x,"expected":expected},separators=(",",":"))+"\n");nvec+=1
        src.close();old.close()
        report["golden_queries"]=nvec;report["sha256"]=hashlib.sha256(BINARY.read_bytes()).hexdigest()
    except Exception as e:report["errors"].append(repr(e))
    report["seconds"]=time.monotonic()-start
    REPORT.write_text(json.dumps(report,indent=2)+"\n");print(json.dumps(report,indent=2),flush=True)
    return int(bool(report["errors"]))
def preflight():
    # Cheap deterministic feature checks before downloading the full corpus.
    d={"street":"preflop","position":"BTN","active_count":2,
       "opponents":[{"position":"BB","behind_bb":98,"street_committed_bb":1,"effective_behind_bb":98}],
       "public_prefix":[["UTG","fold",0],["HJ","fold",0],["CO","fold",0]],
       "pot_committed_bb":1.5,"call_bb":1,"behind_bb":100,"hole":["Kh","Qh"],"board":[],
       "legal_mask":[True,True,True]}
    n=0
    with Path("pluribus-native-preflight.jsonl").open("w") as out:
        for h,b in ((["Kh","Qh"],["Ah","7h","2c","Js","Td"]),
                    (["As","2s"],["3s","4s","5s","4d","Ad"]),
                    (["Ac","Ad"],["Ah","Ks","Kd","Kc","2d"]),
                    (["8c","8d"],["9h","9s","Th","Jh","Qh"])):
            for street,size in zip(STREETS,(0,3,4,5)):
                x=json.loads(json.dumps(d));x["hole"]=h;x["board"]=b[:size];x["street"]=street
                if size:
                    x["call_bb"]=0;x["pot_committed_bb"]=6.5
                    x["legal_mask"]=[False,True,True]
                    x["public_prefix"] += [["BTN","raise",2.5],["BB","call",1.5],["board",b[:3]],["BB","check",0]]
                    for c in b[3:size]:x["public_prefix"] += [["BTN","check",0],["board",[c]],["BB","check",0]]
                k=canonical_state(x)
                out.write(json.dumps({"state":x,"expected":{"keys":[encode(k[name]).hex() for name in NAMES]}})+"\n")
                n+=1
    print("Preflight vectors:",n)
if __name__=="__main__":
    import sys
    if sys.argv[1:]==["--preflight"]:preflight()
    else:raise SystemExit(main())
