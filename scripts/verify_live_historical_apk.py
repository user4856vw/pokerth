#!/usr/bin/env python3
"""Packaging gate: compare generated RCC data, names and tree byte-for-byte
against the application library in the APK. This is not a device runtime test."""
import hashlib
import json
import re
import sys
import zipfile
from pathlib import Path

apk=Path(sys.argv[1])
root=Path(sys.argv[2])
assets=Path("data/historical")
index=assets/"pluribus-live-observations.sqlite"
audit=json.loads((assets/"live-observation-report.json").read_text())
digest=hashlib.sha256(index.read_bytes()).hexdigest()
assert digest==audit["sha256"],"verified index digest mismatch"
assert audit["counts"]=={"preflop":51401,"flop":11760,"turn":7681,"river":5345},"corpus count"
assert index.stat().st_size==audit["database_bytes"],"index size"
# The build workspace receives only the verified production index and report.
# No source snapshots, QA vectors, or obsolete pilot assets are downloaded.
assert {p.name for p in assets.iterdir()}=={"pluribus-live-observations.sqlite","live-observation-report.json"},"unexpected historical assets"
generated=list(root.rglob("qrc_historical_live.cpp"))
assert len(generated)==1,generated
s=generated[0].read_text()
def array(name):
    match=re.search(r"\b"+name+r"\s*\[\s*\]\s*=\s*\{(.*?)\};",s,re.S)
    assert match,name
    body=re.sub(r"/\*.*?\*/|//[^\n]*","",match.group(1),flags=re.S)
    result=bytes(int(x,16) for x in re.findall(r"0x([0-9a-fA-F]{1,2})\b",body))
    assert result,name
    return result
data=array("qt_resource_data")
names=array("qt_resource_name")
tree=array("qt_resource_struct")
assert index.name.encode("utf-16-be") in names,"full index resource missing"
with zipfile.ZipFile(apk) as z:
    assert z.testzip() is None,"APK ZIP CRC"
    libs=[n for n in z.namelist() if n.startswith("lib/") and n.endswith(".so")]
    assert libs and all(n.startswith("lib/arm64-v8a/") for n in libs),"unexpected ABI"
    main=[n for n in libs if "libpokerth_qml-client" in n.rsplit("/",1)[1]]
    assert len(main)==1,main
    elf=z.read(main[0])
    assert elf[:4]==b"\x7fELF" and elf[4:6]==b"\x02\x01" and int.from_bytes(elf[18:20],"little")==183,"not AArch64 ELF"
    assert data in elf,"RCC data missing from packaged native library"
    assert names in elf,"RCC names missing from packaged native library"
    assert tree in elf,"RCC tree missing from packaged native library"
    for name in ("GamePage.qml","KibitzerPanel.qml"):
        assert name.encode("utf-16-be") in elf,"missing QML resource: "+name
    for name in ("verified_wsop23_nlhe.json","recorded-cases.json","expected-results.json",
                 "live-observation-golden.jsonl","live-snapshot-golden.jsonl"):
        assert name.encode("utf-16-be") not in elf,"obsolete/QA resource embedded: "+name
        assert not any(n.endswith("/"+name) or n==name for n in z.namelist()),"obsolete/QA ZIP member: "+name
    info=z.getinfo(main[0])
report={"apk":apk.name,"apk_bytes":apk.stat().st_size,"apk_sha256":hashlib.sha256(apk.read_bytes()).hexdigest(),
        "abi":"arm64-v8a","application_library":main[0],"library_bytes":info.file_size,
        "library_compressed_bytes":info.compress_size,"embedded_rcc_data_bytes":len(data),
        "embedded_rcc_name_bytes":len(names),"embedded_rcc_tree_bytes":len(tree),
        "index_sha256":digest,"human_observations":sum(audit["counts"].values()),
        "index_bytes":index.stat().st_size,"index_digest_verified":True,
        "obsolete_and_qa_resources_absent":True,
        "rcc_payload_in_apk_verified":True,"limitations":"Static packaging check only; device extraction, QML runtime and performance unverified."}
Path("historical-apk-report.json").write_text(json.dumps(report,indent=2)+"\n")
print(json.dumps(report,indent=2))
