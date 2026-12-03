"""Research-only observable-sequence calibration; no PokerTH production changes.

Three mixture components, exact Dirichlet integration and confidence-sequence
outer bounds. The synthetic game is deliberately not a full poker simulation.
"""
import math
from dataclasses import dataclass

K=3
NEG=-math.inf
# Numerical tolerances are for clipping/roundoff, not strategic risk margins.
EPS=1e-10
MAX_CUTS=128 # computational cap: inconclusive falls back, never unsafe approval

def logadd(a,b):
    if a==NEG: return b
    if b==NEG: return a
    a,b=max(a,b),min(a,b)
    return a+math.log1p(math.exp(b-a))

def dot(a,b):
    return sum(x*y for x,y in zip(a,b))

class BayesMixture:
    """Exact posterior over fixed w~Dirichlet(1,1,1).
    A fresh latent component and holding per hand. Histories use marginal
    likelihoods. State is posterior mass over latent allocation counts.
    """
    def __init__(self):
        self.mass={(0,0):1.}
        self.n=0
        self.log_evidence=0.
    def weights(self):
        a=b=0.
        for (i,j),v in self.mass.items():
            a+=v*(i+1);b+=v*(j+1)
        z=self.n+K
        a/=z;b/=z
        return (a,b,1-a-b)
    def predict(self,lik):
        return dot(self.weights(),lik)
    def update(self,lik):
        if len(lik)!=K or any(not math.isfinite(x) or not 0<=x<=1 for x in lik):
            raise ValueError("invalid marginal likelihood")
        pred=self.predict(lik)
        if pred<=0:
            # There is no posterior conditional on an impossible observation.
            # Do not silently skip the event and continue claiming calibration.
            raise ValueError("unsupported observation")
        out={}
        scale=1/((self.n+K)*pred)
        for (i,j),v in self.mass.items():
            for key,weight,l in (((i+1,j),i+1,lik[0]),((i,j+1),j+1,lik[1]),((i,j),self.n-i-j+1,lik[2])):
                if l and v:
                    out[key]=out.get(key,0.)+v*weight*l*scale
        z=sum(out.values())
        if abs(z-1)>1e-8: raise ArithmeticError("posterior normalization")
        self.mass={k:v/z for k,v in out.items()}
        self.n+=1;self.log_evidence+=math.log(pred)
        return pred

class History:
    """Prequential evidence from completed, public observations only.
    Numerator: equal-weight mixture of exact Bayes predictor and a saturated
    categorical Dirichlet predictor per exogenous public context. The latter
    is an independent misspecification diagnostic, not a decision model.
    For every true fixed w, Q(D_t)/P_w(D_t) is a nonnegative test martingale
    (or supermartingale if Q places mass outside P_w's support).
    """
    def __init__(self,likelihoods):
        self.L=likelihoods
        self.bayes=BayesMixture()
        self.counts=[[0]*len(c) for c in likelihoods]
        self.log_sat=0.
        self.unsupported=False
    def likelihood(self,w):
        val=0.
        for c,row in enumerate(self.counts):
            for o,n in enumerate(row):
                if n:
                    q=dot(w,self.L[c][o])
                    if q<=0:return NEG
                    val+=n*math.log(q)
        return val
    def evidence(self):
        return logadd(self.bayes.log_evidence if not self.unsupported else NEG,self.log_sat)-math.log(2)
    def update(self,c,o):
        row=self.counts[c]
        self.log_sat+=math.log((row[o]+1)/(sum(row)+len(row)))
        if not self.unsupported:
            try:self.bayes.update(self.L[c][o])
            except ValueError:self.unsupported=True
        row[o]+=1
    def threshold(self,alpha):
        if not 0<alpha<1:raise ValueError("alpha must be in (0,1)")
        return self.evidence()+math.log(alpha)
    def tangent(self,w):
        """For positive likelihood, affine upper bound of concave log L."""
        value=0.;g=[0.]*K
        for c,row in enumerate(self.counts):
            for o,n in enumerate(row):
                if not n:continue
                l=self.L[c][o];q=dot(w,l)
                if q<=0:return None
                value+=n*math.log(q)
                for i in range(K):g[i]+=n*l[i]/q
        return value,g

def clip(poly,g,b):
    """Keep w with g.w>=b. Small outward numerical slack."""
    if not poly:return []
    tol=EPS*(1+abs(b)+max(abs(x) for x in g))
    b-=tol
    out=[]
    prev=poly[-1];a=dot(g,prev)-b
    for cur in poly:
        z=dot(g,cur)-b
        if (a>=0)!=(z>=0):
            t=a/(a-z)
            out.append(tuple(x+t*(y-x) for x,y in zip(prev,cur)))
        if z>=0:out.append(cur)
        prev,a=cur,z
    return out

SIMPLEX=[(1.,0.,0.),(0.,1.,0.),(0.,0.,1.)]

@dataclass
class Bound:
    status:str
    lower:float
    upper:float
    cuts:int

def robust(history,lik,delta,alpha=.05):
    """Min conditional incremental EV over confidence set.

    Historical region: log P_w(D)>=log Q(D)+log alpha.
    Current prefix has likelihood lik_i and conditional delta_i.
    Objective (w.(lik*delta))/(w.lik); current prefix is NOT added
    to historical counts here. All synthetic likelihoods are positive.
    Tangents form an outer approximation. Min on its polygon vertices
    bounds the true minimum below. No uncertified positive decision.
    """
    if history.unsupported:return Bound("unsupported",NEG,math.inf,0)
    if any(x<=0 for x in lik):return Bound("unsupported-prefix",NEG,math.inf,0)
    target=history.threshold(alpha)
    numerator=[x*y for x,y in zip(lik,delta)]
    def f(w):return dot(w,numerator)/dot(w,lik)
    def feasible(w):return history.likelihood(w)>=target+EPS
    poly=list(SIMPLEX)
    witness=history.bayes.weights()
    upper=f(witness) if feasible(witness) else math.inf
    lower=NEG
    for n in range(MAX_CUTS):
        if not poly:return Bound("empty",NEG,math.inf,n)
        candidate=min(poly,key=f)
        lower=f(candidate)
        # Exact extrema of linear-fractional objective on polygon occur at vertices.
        if feasible(candidate):return Bound("certified",lower,lower,n)
        if upper<math.inf and lower>EPS:return Bound("positive-certified",lower,upper,n)
        if upper<=EPS:return Bound("nonpositive-witness",lower,upper,n)
        # Use a feasible midpoint if available; improves upper bound but
        # never shrinks the outer region without a valid tangent.
        centroid=tuple(sum(w[i] for w in poly)/len(poly) for i in range(K))
        if feasible(centroid):upper=min(upper,f(centroid))
        v=history.tangent(candidate)
        if v is None:
            # Interior point has positive probabilities if any model does.
            v=history.tangent(centroid)
            if v is None:return Bound("unsupported",NEG,math.inf,n)
            anchor=centroid
        else:anchor=candidate
        value,g=v
        # L(w)<=L(anchor)+g.(w-anchor). Thus feasible points
        # must satisfy this linear inequality.
        poly=clip(poly,g,target-value+dot(g,anchor))
    if upper<math.inf and lower>EPS:return Bound("positive-certified",lower,upper,MAX_CUTS)
    return Bound("inconclusive",lower,upper,MAX_CUTS)

def g2(history,lik,delta):
    if history.unsupported:return None
    w=history.bayes.weights()
    den=dot(w,lik)
    return dot(w,[x*y for x,y in zip(lik,delta)])/den if den>0 else None
