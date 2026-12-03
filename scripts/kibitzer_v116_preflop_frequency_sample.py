"""Prospective deterministic stratified sampling of census folds.
All bins are audit geometry, never strategy parameters. No payoff inputs."""
import csv,hashlib,json,re,statistics,sys
from collections import defaultdict
from pathlib import Path
FIELDS="seed ordinal hand street bb stack committed pot price minraise maxraise opponents allin field role button sb bbi effective_stack aggressions previously_raised action paid family hu_closed river_terminal canraise".split()
def order(s):return hashlib.sha256(("v116-preflop-frequency-discovery-v1:"+s).encode()).hexdigest()
def main(path):
    p=Path(path)
    table=Path("src/gui/qt6-qml/cpp/kibitzer_empirical_model.h").read_text()
    m=re.search(r"equityRank\[13\]\[13\]=\{(.*?)\};",table,re.S)
    assert m
    vals=list(map(int,re.findall(r"\d+",m.group(1))));assert len(vals)==169
    def rank(a,b):
        lo,hi=sorted((a%13,b%13))
        return vals[13*lo+hi] if a//13==b//13 else vals[13*hi+lo]
    def hand(a,b):
        ranks="23456789TJQKA";lo,hi=sorted((a%13,b%13))
        return ranks[hi]+ranks[lo]+("" if lo==hi else "s" if a//13==b//13 else "o")
    states={}
    for line in (p/"public-states.txt").read_text().splitlines():
        a=line.split();k=(int(a[1]),int(a[3]));assert k not in states
        states[k]=line
    groups=defaultdict(list)
    for x in csv.DictReader(open(p/"decisions.csv"),fieldnames=FIELDS):
        if x["street"]!="0" or x["action"]!="fold" or int(x["aggressions"])>1:continue
        r={k:v if k in ("action","family") else int(v) for k,v in x.items()}
        k=(r["seed"],r["ordinal"]);s=states[k].split();a,b=map(int,s[11:13])
        r["handclass"]=hand(a,b);r["rank"]=rank(a,b);r["line"]=states[k]
        stack=r["effective_stack"]/r["bb"]
        depth="0-10" if stack<10 else "10-20" if stack<20 else "20+"
        pos="BB" if r["bbi"] else "SB" if r["sb"] else "BTN" if r["button"] else "other"
        g=(r["aggressions"],depth,pos)
        groups[g].append(r)
    assert sum(map(len,groups.values()))==5285
    manifest=[];pop=[]
    for g,rs in sorted(groups.items()):
        # Split each geometry into equal-count strength halves. Hash breaks
        # exact rank ties deterministically, without referencing payoffs.
        rs.sort(key=lambda r:(r["rank"],order(str((r["seed"],r["ordinal"])))))
        cut=len(rs)//2
        for strength,part in (("lower",rs[:cut]),("upper",rs[cut:])):
            if not part:continue
            label="/".join(map(str,(*g,strength)))
            part.sort(key=lambda r:order("select:"+str((r["seed"],r["ordinal"]))))
            chosen=part[:2]
            pop.append(dict(stratum=label,population=len(part),selected=len(chosen)))
            for r in chosen:
                r["stratum"]=label;r["population"]=len(part);r["selected"]=len(chosen)
                r["case"]=len(manifest);manifest.append(r)
    with open("selected-states.txt","w") as f:
        for r in manifest:print(r["case"],r["line"],file=f)
    for r in manifest:del r["line"]
    with open("selection.json","w") as f:json.dump(dict(population=5285,strata=pop,cases=manifest),f,indent=2)
    print("SELECTED",len(manifest),"cases",len(pop),"strata; all 5285 target folds represented")
    print("COVERAGE",json.dumps(pop))
if __name__=="__main__":main(sys.argv[1])
