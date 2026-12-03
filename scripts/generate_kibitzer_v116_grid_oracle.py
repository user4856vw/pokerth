"""Generate independent Python oracle rows for the C++ bounded grid."""
import random
from kibitzer_v116_change_calibration import GridBayes
from benchmark_kibitzer_v116_calibration import L
rng=random.Random(2600600000)
with open("grid-fixtures.txt","w") as f:
    for order,nodes,mass in ((2,1,.5),(6,4,.5),(12,8,.5),(12,8,1.),(24,16,.5)):
        n=96
        print("CASE",order,nodes,mass,n,file=f)
        g=GridBayes(order,nodes,mass)
        for t in range(n):
            l=L[t%2][rng.randrange(4)] if t%5 else tuple(rng.random() for _ in range(3))
            if t%17==0:l=(0.,l[1],l[2])
            g.update(l)
            print(*l,g.log_evidence,*g.weights(),g.hazard_mean(),g.stationary_probability(),file=f)
