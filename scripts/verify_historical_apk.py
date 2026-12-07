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
digests={
    "pluribus-compact-v2.sqlite":"f44905ad54645e1981fe120b96cfa36d7c775a7bd77e5f739aa6167a4a355d1f",
    "pluribus-policy-v1.json":"6997c7da8dc8cdfec907d6d3eed9c1b80f582d798cac7d8f6151b513dceb0b74",
}
for name,digest in digests.items():
    assert hashlib.sha256((assets/name).read_bytes()).hexdigest()==digest,name
cases=json.loads((assets/"recorded-cases.json").read_text())
assert len(cases)==32
fields={"street","position","hole","board","active_count","pot_committed_bb","call_bb","behind_bb","opponents","public_prefix","legal_mask"}
opp={"position","behind_bb","street_committed_bb","effective_behind_bb"}
for c in cases:
    assert set(c)=={"source_id","state"} and set(c["state"])==fields
    assert all(set(o)==opp for o in c["state"]["opponents"])
generated=list(root.rglob("qrc_historical_study.cpp"))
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
for name in (*digests,"recorded-cases.json"):
    assert name.encode("utf-16-be") in names,name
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
    info=z.getinfo(main[0])
report={"apk":apk.name,"apk_bytes":apk.stat().st_size,"apk_sha256":hashlib.sha256(apk.read_bytes()).hexdigest(),
        "abi":"arm64-v8a","application_library":main[0],"library_bytes":info.file_size,
        "library_compressed_bytes":info.compress_size,"embedded_rcc_data_bytes":len(data),
        "embedded_rcc_name_bytes":len(names),"embedded_rcc_tree_bytes":len(tree),
        "database_and_policy_digest_verified":True,"case_count":len(cases),
        "rcc_payload_in_apk_verified":True,"limitations":"Static packaging check only; device extraction, QML runtime and performance unverified."}
Path("historical-apk-report.json").write_text(json.dumps(report,indent=2)+"\n")
print(json.dumps(report,indent=2))
