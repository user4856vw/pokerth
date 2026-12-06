#!/usr/bin/env python3
"""Only mutate disposable copies. The original verified artifact is never written."""
import pathlib
import shutil
import sqlite3
import sys
import hashlib

source=pathlib.Path(sys.argv[1])
out=pathlib.Path(sys.argv[2])
out.mkdir(parents=True,exist_ok=True)
expected="f44905ad54645e1981fe120b96cfa36d7c775a7bd77e5f739aa6167a4a355d1f"
assert hashlib.sha256(source.read_bytes()).hexdigest()==expected,"source database digest mismatch"
with sqlite3.connect(source.resolve().as_uri()+"?mode=ro",uri=True) as db:
    pid=db.execute("SELECT id FROM partition WHERE cohort='human_candidate' AND street='preflop'").fetchone()[0]
    key=bytes.fromhex("03020303010101030101")
    assert db.execute("SELECT count(*) FROM node WHERE partition_id=? AND name=0 AND key=?",(pid,key)).fetchone()[0]==1
def mutate(name,sql,args=(),node=False):
    path=out/(name+".sqlite")
    shutil.copyfile(source,path)
    with sqlite3.connect(path) as db:
        cur=db.execute(sql,args)
        if node:assert cur.rowcount==1
def change(name,column,value):
    mutate(name,f"UPDATE node SET {column}=? WHERE partition_id=? AND name=0 AND key=?",(value,pid,key),True)
mutate("schema","PRAGMA user_version=999")
mutate("token","UPDATE meta SET v='[]' WHERE k='key_tokens'")
mutate("partition","UPDATE partition SET n=1000001 WHERE id=?",(pid,))
(out/"truncated.sqlite").write_bytes(source.read_bytes()[:100])
change("count","fold_n",-1)
change("overflow","fold_n",2147483648)
change("type","fold_n","not an integer")
change("eligibility","eligible",7)
change("posting","postings",b"\x01\x02\x03")
print("Prepared nine corrupt fixtures; original SHA-256 verified.")
