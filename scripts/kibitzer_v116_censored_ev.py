"""Censor-aware terminal incremental EV. Research-only public observation API."""
from dataclasses import dataclass
import math
from kibitzer_v116_calibration import logadd, NEG

@dataclass(frozen=True)
class PublicEvent:
    context:int
    action:int
    # Publicly revealed payoff-relevant outcome (hero win/tie/loss), or None.
    # This can come from settlement, not necessarily a revealed hole-card pair.
    outcome:int|None=None

class BettingEvidence:
    """One-sided e-process for E[X|past]<=0, bounded X in [a,b], a<0.
    Mixture over nonnegative bets lambda in [0,-1/a).
    Fixed quadrature nodes are numerical/alternative choices; any such
    mixture is valid, irrespective of how well it approximates the integral.
    """
    def __init__(self,a,b,nodes=32):
        if not math.isfinite(a+b) or a>=0 or b<0 or nodes<1:
            raise ValueError("invalid betting domain")
        self.a=a;self.b=b
        self.lambdas=[(j+.5)/nodes/(-a) for j in range(nodes)]
        self.logs=[0.]*nodes
    def update(self,x):
        if not math.isfinite(x) or not self.a<=x<=self.b:
            raise ValueError("outcome outside declared domain")
        for i,k in enumerate(self.lambdas):self.logs[i]+=math.log1p(k*x)
    @property
    def log_e(self):
        z=NEG
        for x in self.logs:z=logadd(z,x)
        return z-math.log(len(self.logs))

class CensoredEV:
    """Sharp no-assumption population identification interval:
    E[revealed delta + missing*min(delta)] <= E[delta] <=
    E[revealed delta + missing*max(delta)].
    Empirical envelope means are NOT confidence bounds. The two e-processes
    test signs of the envelopes, with caller-declared error allocation.
    Missing outcome is never imputed from an opponent model.
    """
    def __init__(self,gains,alpha,nodes=32):
        self.gains=tuple(gains);self.lo=min(gains);self.hi=max(gains)
        if len(gains)!=3 or not self.lo<0<self.hi or not 0<alpha<1:
            raise ValueError("invalid payoff/confidence domain")
        self.alpha=alpha;self.n=self.revealed=0
        self.lower_sum=self.upper_sum=self.observed_sum=0.
        self.pos=BettingEvidence(self.lo,self.hi,nodes)
        self.neg=BettingEvidence(-self.hi,-self.lo,nodes)
    def update(self,outcome):
        if outcome is not None and (type(outcome) is not int or outcome not in range(3)):
            raise ValueError("invalid public outcome")
        self.n+=1
        if outcome is None:a,b=self.lo,self.hi
        else:
            a=b=self.gains[outcome];self.revealed+=1;self.observed_sum+=a
        self.lower_sum+=a;self.upper_sum+=b
        self.pos.update(a);self.neg.update(-b)
    def certified_positive(self):
        return self.pos.log_e>=-math.log(self.alpha)
    def certified_negative(self):
        return self.neg.log_e>=-math.log(self.alpha)
    def empirical_bounds(self):
        return (self.lower_sum/self.n,self.upper_sum/self.n) if self.n else (self.lo,self.hi)
    def naive_gain(self):
        return self.observed_sum/self.revealed if self.revealed else 0.

class PublicCalibration:
    """No actual holding, simulator, model ID or candidate-action feedback.
    Baseline logging policy held fixed; only completed observations update.
    One-sided alpha allocated across contexts AND directions.
    """
    def __init__(self,gains,alpha=.05,nodes=32,counter_code=3):
        self.contexts=[CensoredEV(g,alpha/(2*len(gains)),nodes) for g in gains]
        self.counter_code=counter_code
    def observe(self,event):
        if type(event.context) is not int or not 0<=event.context<len(self.contexts):
            raise ValueError("invalid public context")
        if event.action==self.counter_code:self.contexts[event.context].update(event.outcome)
        elif event.outcome is not None:raise ValueError("unexpected counter outcome")

def joint_likelihood(event,models,priors,hand_probs,marginals,known_reveal):
    """Use revealed outcome only when disclosure rule is public/deterministic.
    Unknown MNAR: use public betting path marginal; no revealed-only update.
    known_reveal is per-context deterministic availability on counterraise,
    or None (unknown). Does not infer availability from observed outcome.
    """
    c,o=event.context,event.action
    if known_reveal is None or o!=3:return marginals[c][o]
    if known_reveal[c]:
        if event.outcome is None:raise ValueError("declared observable outcome missing")
        h=event.outcome
        if type(h) is not int or not 0<=h<3:raise ValueError("invalid outcome")
        return tuple(priors[c][h]*hand_probs(m,h)[o] for m in models)
    if event.outcome is not None:raise ValueError("outcome inconsistent with disclosure")
    return marginals[c][o]
