import itertools
import math
import unittest
from kibitzer_v116_censored_ev import *
from benchmark_kibitzer_v116_calibration import MODELS,PRIORS,L,hand_probs
class CensoredTests(unittest.TestCase):
    def test_all_missing(self):
        c=CensoredEV((-6,-2,2),.05)
        for _ in range(100):c.update(None)
        self.assertEqual(c.empirical_bounds(),(-6,2))
        self.assertFalse(c.certified_positive())
        self.assertFalse(c.certified_negative())
    def test_sharp_interval_exhaustive(self):
        for observed in itertools.product((None,0,1,2),repeat=4):
            c=CensoredEV((-6,-2,2),.05)
            for x in observed:c.update(x)
            values=[]
            for h in itertools.product(range(3),repeat=observed.count(None)):
                it=iter(h)
                values.append(sum(c.gains[next(it) if x is None else x] for x in observed)/len(observed))
            self.assertEqual(c.empirical_bounds(),(min(values),max(values)))
    def test_betting_null(self):
        # Exhaustive finite-support distribution with mean exactly zero:
        # factors must integrate to one for any fixed lambda.
        for n in (1,4,32):
            a=BettingEvidence(-6,2,n)
            self.assertTrue(all(abs(.25*(1-6*k)+.75*(1+2*k)-1)<1e-14 for k in a.lambdas))
        # Negative/no evidence cannot certify positive.
        a=CensoredEV((-6,-2,2),.05)
        for _ in range(80):a.update(0)
        self.assertFalse(a.certified_positive());self.assertTrue(a.certified_negative())
        b=CensoredEV((-6,-2,2),.05)
        for _ in range(80):b.update(2)
        self.assertTrue(b.certified_positive());self.assertFalse(b.certified_negative())
    def test_mnar_not_imputed(self):
        c=CensoredEV((-6,-2,2),.05)
        for _ in range(100):c.update(2);c.update(None)
        self.assertEqual(c.naive_gain(),2)
        self.assertEqual(c.empirical_bounds(),(-2,2))
        self.assertFalse(c.certified_positive())
    def test_known_joint_normalizes(self):
        for c in range(len(PRIORS)):
            for m in range(3):
                z=sum(L[c][o][m] for o in range(3))
                z+=sum(joint_likelihood(PublicEvent(c,3,h),MODELS,PRIORS,hand_probs,L,[True,True])[m] for h in range(3))
                self.assertAlmostEqual(z,1.)
    def test_unknown_selection_does_not_change_likelihood(self):
        for h in (None,0,1,2):
            self.assertEqual(joint_likelihood(PublicEvent(0,3,h),MODELS,PRIORS,hand_probs,L,None),L[0][3])
        with self.assertRaises(ValueError):
            joint_likelihood(PublicEvent(0,3,None),MODELS,PRIORS,hand_probs,L,[True,False])
    def test_public_no_update_on_other_action(self):
        c=PublicCalibration([(-6,-2,2),(2,0,-2)])
        c.observe(PublicEvent(0,2))
        self.assertEqual(c.contexts[0].n,0)
        c.observe(PublicEvent(0,3,None));self.assertEqual(c.contexts[0].n,1)
if __name__=="__main__":unittest.main()
