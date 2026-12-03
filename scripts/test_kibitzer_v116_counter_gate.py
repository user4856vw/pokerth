import unittest
from kibitzer_v116_counter_gate import classify, promotion_eligible
def row(**kw):
    d=dict(first_changes=0,counter_changes=0,counter_events=0,mean=0,
           worst_draw=0,negative_draws=0,old_mean=2,new_mean=2,hi3=0)
    d.update(kw);return d
class GateTests(unittest.TestCase):
    def test_structural(self):
        for m in (3,4):
            self.assertEqual(classify(m,[row()],0,0),"STRUCTURAL_EQUIVALENCE")
            self.assertEqual(classify(m,[row(counter_events=1)],0,0),"EQUIVALENCE_VIOLATION")
            self.assertEqual(classify(m,[row(new_mean=3)],0,0),"EQUIVALENCE_VIOLATION")
    def test_unobserved_is_not_equivalent(self):
        self.assertEqual(classify(0,[row()],0,0),"INCONCLUSIVE_NO_INTERVENTION")
    def test_scope_and_harm(self):
        self.assertEqual(classify(0,[row(first_changes=1)],1,2),"SCOPE_VIOLATION")
        self.assertEqual(classify(0,[row(counter_events=1,counter_changes=1,hi3=-1)],1,2),"HARM")
        self.assertEqual(classify(0,[row(counter_events=1,counter_changes=1)],-2,-1),"HARM")
    def test_positive_and_inconclusive(self):
        r=row(counter_events=1,counter_changes=1,hi3=2,mean=1,new_mean=3)
        self.assertEqual(classify(1,[r],.1,2),"IMPROVEMENT")
        self.assertEqual(classify(1,[r],-.1,2),"INCONCLUSIVE")
    def test_all_hypotheses(self):
        r={(p,m):"STRUCTURAL_EQUIVALENCE" if m in (3,4) else "IMPROVEMENT" for p in range(3) for m in range(7)}
        self.assertTrue(promotion_eligible(r))
        r[0,0]="INCONCLUSIVE";self.assertFalse(promotion_eligible(r))
        del r[0,0];self.assertFalse(promotion_eligible(r))
if __name__=="__main__":unittest.main()
