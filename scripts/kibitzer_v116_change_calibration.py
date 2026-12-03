"""Bounded-state change-aware calibration research; no production dependencies."""
import math
from kibitzer_v116_calibration import K, NEG, EPS, dot, logadd, History, Bound, robust

def simplex_grid(order):
    """Equal-area centroids of the order^2 triangles in a simplex.
    Uniform Dirichlet quadrature; no boundary mass overweight."""
    if order<1:raise ValueError("invalid quadrature order")
    out=[]
    for i in range(order):
        for j in range(order-i):
            a=(i+1/3)/order;b=(j+1/3)/order
            out.append((a,b,1-a-b))
            if i+j<order-1:
                a=(i+2/3)/order;b=(j+2/3)/order
                out.append((a,b,1-a-b))
    if len(out)!=order**2:raise ArithmeticError("grid cardinality")
    return out

def hazards(nodes,stationary_mass=.5):
    """Point mass at stationary plus Jeffreys Beta(1/2,1/2) hazard prior.
    Gauss-Chebyshev quadrature via uniform angles. Explicit hypothesis,
    not fitted forgetting. Hazard remains latent and learned."""
    if nodes<1 or not 0<=stationary_mass<=1:raise ValueError("hazard prior")
    h=[(0.,stationary_mass)] if stationary_mass else []
    h.extend(((1-math.cos(math.pi*(j+.5)/nodes))/2,(1-stationary_mass)/nodes)
             for j in range(nodes) if stationary_mass<1)
    return h

class GridBayes:
    """Bayesian finite quadrature HMM over mixture weights and fixed latent h.
    Each hand: with probability h redraw w from base prior, otherwise keep w.
    State O(grid*hazard_nodes), independent of history length.
    """
    def __init__(self,order=12,hazard_nodes=8,stationary_mass=1.):
        self.grid=simplex_grid(order)
        self.hazards=hazards(hazard_nodes,stationary_mass)
        m=len(self.grid)
        self.banks=[[p/m]*m for _,p in self.hazards]
        self.n=0;self.log_evidence=0.;self.unsupported=False
        self._weights=None
    def weights(self):
        if self._weights is None:
            v=[0.]*K
            for bank in self.banks:
                for p,w in zip(bank,self.grid):
                    for i in range(K):v[i]+=p*w[i]
            z=sum(v)
            if z<=0:raise ArithmeticError("empty predictive posterior")
            self._weights=tuple(x/z for x in v)
        return self._weights
    def predict(self,lik):
        return dot(self.weights(),lik)
    def update(self,lik):
        if len(lik)!=K or any(not math.isfinite(x) or not 0<=x<=1 for x in lik):
            raise ValueError("invalid likelihood")
        q=[dot(w,lik) for w in self.grid]
        updated=[[p*l for p,l in zip(bank,q)] for bank in self.banks]
        z=sum(map(sum,updated))
        if z<=0:
            self.unsupported=True;raise ValueError("unsupported observation")
        if abs(z-self.predict(lik))>1e-10:raise ArithmeticError("predictive mismatch")
        # Posterior after current public observation, then transition to
        # NEXT hand; one update per completed hand. No hidden information.
        self.banks=[]
        for (h,_),bank in zip(self.hazards,updated):
            bank=[p/z for p in bank]
            reset=h*sum(bank)/len(bank)
            self.banks.append([(1-h)*p+reset for p in bank])
        if abs(sum(map(sum,self.banks))-1)>1e-9:raise ArithmeticError("bank mass")
        self.n+=1;self.log_evidence+=math.log(z);self._weights=None
        return z
    def hazard_mean(self):
        return sum(h*sum(b) for (h,_),b in zip(self.hazards,self.banks))
    def stationary_probability(self):
        return sum(sum(b) for (h,_),b in zip(self.hazards,self.banks) if h==0)
    @property
    def states(self):return len(self.grid)*len(self.banks)

class GridHistory(History):
    def __init__(self,L,order=12):
        super().__init__(L)
        self.bayes=GridBayes(order,stationary_mass=1.)

class EpochHistory(GridHistory):
    """Stationary confidence region for an explicitly delimited epoch.
    Alternative numerator is proper adaptive HMM/saturated prequential mix.
    Reset only after certified rejection. No guarantee across an undetected
    strategy switch. Never claim confidence set covers time-varying truth.
    """
    def __init__(self,L,order=12,hazard_nodes=8,stationary_mass=.5):
        super().__init__(L,order)
        self.adaptive=GridBayes(order,hazard_nodes,stationary_mass)
    def update(self,c,o):
        super().update(c,o)
        if not self.adaptive.unsupported:
            try:self.adaptive.update(self.L[c][o])
            except ValueError:pass
    def evidence(self):
        return logadd(self.adaptive.log_evidence if not self.adaptive.unsupported else NEG,self.log_sat)-math.log(2)

def reject_stationary(history,alpha,iterations=32):
    """Certified global maximum log L upper bound via concavity.
    If no certificate, report inconclusive, never force a reset.
    """
    if history.unsupported:return True
    target=history.threshold(alpha)
    w=history.bayes.weights()
    for _ in range(iterations):
        z=history.tangent(w)
        if z is None:return False
        f,g=z
        if f>=target+EPS:return False # feasible witness
        # Global tangent upper bound on simplex, with outward rounding.
        upper=f+max(g)-dot(g,w)+EPS*(1+abs(f)+max(map(abs,g)))
        if upper<target:return True
        i=max(range(K),key=lambda j:g[j])
        v=tuple(float(j==i) for j in range(K))
        d=tuple(y-x for x,y in zip(w,v))
        if dot(g,d)<=EPS:return False
        # Concave line search (derivative nonincreasing). Finite bisection
        # is numerical approximation; only global upper bound certifies.
        lo,hi=0.,1.
        for _ in range(24):
            mid=(lo+hi)/2
            q=tuple(x+mid*y for x,y in zip(w,d))
            zz=history.tangent(q)
            if zz is not None and dot(zz[1],d)>0:lo=mid
            else:hi=mid
        w=tuple(x+((lo+hi)/2)*y for x,y in zip(w,d))
    return False

class ChangeRobust:
    """G3a: alpha-spent robust epochs, with prequential rejection.
    For a truly stationary sequence, first false rejection bounded by alpha_1;
    each stationary epoch conditionally gets alpha_j. No guarantee in
    epochs containing real changes or under misspecified likelihoods."""
    def __init__(self,L,alpha=.05,order=12,hazard_nodes=8,stationary_mass=.5):
        if not 0<alpha<1:raise ValueError("alpha")
        self.L=L;self.alpha=alpha;self.order=order
        self.hazard_nodes=hazard_nodes;self.stationary_mass=stationary_mass
        self.epoch=1;self.t=0;self.resets=[];self._reset()
    def _reset(self):
        self.history=EpochHistory(self.L,self.order,self.hazard_nodes,self.stationary_mass)
    @property
    def epoch_alpha(self):return self.alpha/(self.epoch*(self.epoch+1))
    def choose(self,lik,delta):
        return robust(self.history,lik,delta,self.epoch_alpha)
    def update(self,c,o):
        self.history.update(c,o);self.t+=1
        if reject_stationary(self.history,self.epoch_alpha):
            self.resets.append(self.t);self.epoch+=1;self._reset()
            return True
        return False

def weighted_gain(predictor,lik,delta):
    if predictor.unsupported:return None
    w=predictor.weights();z=dot(w,lik)
    return dot(w,[x*y for x,y in zip(lik,delta)])/z if z>0 else None
