#!/usr/bin/env python3
"""Manual connectivity smoke test. No strategic statistics or corpus persistence."""
import io
import json
import re
import time
import urllib.parse
import urllib.request
from pathlib import Path

DATASET = "takara-ai/poker_hands"
SERVER = "https://datasets-server.huggingface.co/"
BUDGET = 20_000_000  # HTTP response bodies only; excludes protocol overhead.
used = 0
report = {}

def fetch(url, byte_range=None):
    global used
    headers = {"Accept-Encoding": "identity"}
    if byte_range:
        headers["Range"] = "bytes=%d-%d" % byte_range
    with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=15) as r:
        if byte_range:
            expected = f"bytes {byte_range[0]}-{byte_range[1]}/"
            if r.status != 206 or not r.headers.get("Content-Range", "").startswith(expected):
                raise ValueError("Server did not honor exact byte range")
        limit = min(BUDGET-used, byte_range[1]-byte_range[0]+1 if byte_range else 2_000_000)
        if limit <= 0:
            raise ValueError("Transfer budget exhausted")
        length = r.headers.get("Content-Length")
        if length is None or int(length) > limit:
            raise ValueError("Missing or excessive Content-Length; refusing body")
        if byte_range and int(length) != byte_range[1]-byte_range[0]+1:
            raise ValueError("Unexpected range length")
        data = r.read(int(length))
        used += len(data)
        if len(data) != int(length):
            raise ValueError("Truncated body")
        return data

def api(name, **kwargs):
    return json.loads(fetch(SERVER + name + "?" + urllib.parse.urlencode({"dataset": DATASET, **kwargs})))

class RemoteFile(io.RawIOBase):
    def __init__(self, url, size):
        self.url, self.size, self.pos = url, size, 0
    def readable(self): return True
    def seekable(self): return True
    def tell(self): return self.pos
    def seek(self, offset, whence=0):
        pos = offset + {0:0, 1:self.pos, 2:self.size}[whence]
        if pos < 0: raise ValueError("Negative seek")
        self.pos = pos
        return pos
    def read(self, n=-1):
        n = min(self.size-self.pos, n if n >= 0 else self.size)
        if n <= 0: return b""
        data = fetch(self.url, (self.pos, self.pos+n-1))
        self.pos += len(data)
        return data
    def readinto(self, b):
        data = self.read(len(b))
        b[:len(data)] = data
        return len(data)

def test(name, fn):
    start, before = time.monotonic(), used
    try:
        value = fn()
        report[name] = {"status":"pass", "result":value}
    except Exception as e:
        report[name] = {"status":"fail", "error":str(e)}
    report[name].update(seconds=round(time.monotonic()-start,3), bytes=used-before)
    print(name, json.dumps(report[name]), flush=True)

def main():
    context = {}
    def metadata():
        doc = json.loads(fetch("https://huggingface.co/api/datasets/"+DATASET))
        assert doc.get("sha"), "No revision"
        return {"revision":doc["sha"]}
    def schema():
        splits = api("splits")["splits"]
        assert splits
        s = splits[0]
        context.update(config=s["config"], split=s["split"])
        doc = api("rows", **context, offset=0, length=1)
        fields = [f["name"] for f in doc["features"]]
        assert {"variant","actions","players","starting_stacks","source_file"} <= set(fields)
        return {"splits":splits,"fields":fields,"rows":doc.get("num_rows_total")}
    def sample():
        rows = api("rows", **context, offset=0, length=10)["rows"]
        assert len(rows)==10
        assert all(isinstance(r["row"]["actions"],list) for r in rows)
        return {"rows":len(rows),"action_lengths":[len(r["row"]["actions"]) for r in rows],
                "placeholder_actions":sum(r["row"]["actions"]==["["] for r in rows)}
    def filtered():
        rows = api("filter", **context, where='"variant" = \'NT\'', offset=0, length=10)["rows"]
        assert rows and all(r["row"]["variant"]=="NT" for r in rows)
        return {"matching_rows":len(rows),"placeholder_actions":sum(r["row"]["actions"]==["["] for r in rows)}
    def parquet():
        import pyarrow.parquet as pq
        import duckdb
        files = api("parquet")["parquet_files"]
        f = next(f for f in files if f["config"]==context["config"] and f["split"]==context["split"])
        with RemoteFile(f["url"], f["size"]) as remote:
            p = pq.ParquetFile(remote, pre_buffer=False)
            batch = next(p.iter_batches(batch_size=10, row_groups=[0], columns=["variant","source_file"]))
            import pyarrow as pa
            table = pa.Table.from_batches([batch])
            with duckdb.connect() as con:
                con.register("sample",table)
                result = con.execute("SELECT variant, count(*) FROM sample GROUP BY variant ORDER BY variant").fetchall()
            return {"shard_bytes":f["size"],"shard_rows":p.metadata.num_rows,
                    "projected_rows":table.num_rows,"group_counts":result,
                    "method":"bounded remote Parquet ranges via PyArrow; SQL on sample via DuckDB"}
    for name, fn in [("T1",metadata),("T2",schema),("T3",sample),("T4",filtered),("T5",parquet)]:
        test(name,fn)
    report["response_body_bytes"]=used
    Path("historical-access-report.json").write_text(json.dumps(report,indent=2)+"\n")
    return 0 if all(report[t]["status"]=="pass" for t in ("T1","T2","T3","T4","T5")) else 1

if __name__=="__main__":
    raise SystemExit(main())
