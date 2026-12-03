"""Prospective gate for a frozen-first, terminal counterraise-only policy.

Never apply to the historical D which was allowed to change first responses.
No promotion on selected cases. Caller must supply fresh independent cohort
rows, including zero effects; confidence bounds clustered by tournament.
"""
import math

STRUCTURAL_TERMINAL_MODELS = frozenset((3, 4))
def classify(model, rows, lo3, hi3):
    if model not in range(7) or not rows or not all(math.isfinite(x) for x in (lo3,hi3)) or lo3>hi3:
        raise ValueError("invalid or missing cohort")
    if any(int(r["first_changes"]) for r in rows):
        return "SCOPE_VIOLATION"
    changed=sum(int(r["counter_changes"]) for r in rows)
    events=sum(int(r["counter_events"]) for r in rows)
    if changed>events or any(int(r["counter_changes"])<0 or int(r["counter_events"])<0 or
          int(r["counter_changes"])>int(r["counter_events"]) for r in rows):
        return "SCOPE_VIOLATION"
    if model in STRUCTURAL_TERMINAL_MODELS:
        if events or changed or lo3!=0 or hi3!=0 or any(
            float(r["mean"])!=0 or float(r["worst_draw"])!=0 or
            int(r["negative_draws"])!=0 or float(r["old_mean"])!=float(r["new_mean"]) for r in rows):
            return "EQUIVALENCE_VIOLATION"
        return "STRUCTURAL_EQUIVALENCE"
    if hi3<0 or any(float(r["hi3"])<0 for r in rows):
        return "HARM"
    if events==0 or changed==0:
        return "INCONCLUSIVE_NO_INTERVENTION"
    if lo3>0:
        return "IMPROVEMENT"
    return "INCONCLUSIVE"

def promotion_eligible(results):
    """Exactly all 3 x 7 prespecified hypotheses; at least one actual gain."""
    if set(results)!={(p,m) for p in range(3) for m in range(7)}:
        return False
    return all(
        (status=="STRUCTURAL_EQUIVALENCE" if m in STRUCTURAL_TERMINAL_MODELS
         else status=="IMPROVEMENT")
        for (p,m),status in results.items()
    ) and any(s=="IMPROVEMENT" for s in results.values())
