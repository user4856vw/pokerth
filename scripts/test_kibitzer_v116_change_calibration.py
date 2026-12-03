import itertools
import math
import unittest
from kibitzer_v116_change_calibration import *
from kibitzer_v116_calibration import BayesMixture,g2
class ChangeTests(unittest.TestCase):
    def test_grid(self):
        for n in (1,2,7,12):
            g=simplex_grid(n)
            self.assertEqual(len(g),n*n)
            self.assertTrue(all(min(w)>0 and abs(sum(w)-1)<1e-12 for w in g))
            for i in range(K):self.assertAlmostEqual(sum(w[i] for w in g)/len(g),1/3)
    def test_hmm_enumeration_oracle(self):
        # Exhaustive latent weights and switch/no-switch transitions;
        # order 2, three observations, two latent hazard banks.
        g=GridBayes(2,1,.5);L=[(.2,.6,.4),(.7,.1,.3),(.4,.5,.9)]
        for l in L:g.update(l)
        joint=[[0.]*len(g.grid) for _ in g.hazards]
        for k,(h,p) in enumerate(g.hazards):
            for path in itertools.product(range(len(g.grid)),repeat=len(L)+1):
                mass=p/len(g.grid)
                for t,l in enumerate(L):
                    mass*=dot(g.grid[path[t]],l)
                    mass*=((1-h) if path[t+1]==path[t] else 0)+h/len(g.grid)
                joint[k][path[-1]]+=mass
        z=sum(map(sum,joint))
        self.assertAlmostEqual(math.exp(g.log_evidence),z,places=13)
        for bank,true in zip(g.banks,joint):
            for a,b in zip(bank,true):self.assertAlmostEqual(a,b/z,places=13)
    def test_stationary_quadrature(self):
        e=BayesMixture();g=GridBayes(32)
        for i in range(24):
            l=(.2,.6,.4) if i%3 else (.7,.1,.3)
            e.update(l);g.update(l)
        self.assertLess(max(abs(a-b) for a,b in zip(e.weights(),g.weights())),.005)
    def test_uninformative(self):
        g=GridBayes(5,4,.5)
        for _ in range(20):g.update((.2,.2,.2))
        self.assertAlmostEqual(g.stationary_probability(),.5)
        for w in g.weights():self.assertAlmostEqual(w,1/3)
    def test_unsupported(self):
        g=GridBayes(3)
        with self.assertRaises(ValueError):g.update((0,0,0))
        self.assertIsNone(weighted_gain(g,(.1,.2,.3),(1,-1,0)))
    def test_ood_rejection(self):
        c=ChangeRobust([[(.001,.002,.003),(.999,.998,.997)]],order=4,hazard_nodes=2)
        for _ in range(12):c.update(0,0)
        self.assertTrue(c.resets)
        self.assertGreater(c.epoch,1)
        self.assertLess(c.epoch_alpha,.05/2)
        self.assertEqual(c.history.bayes.n,12-c.resets[-1])
    def test_no_forced_reset(self):
        c=ChangeRobust([[(.5,.5,.5),(.5,.5,.5)]],order=4,hazard_nodes=2)
        for i in range(40):c.update(0,i%2)
        self.assertEqual(c.resets,[])
        self.assertLessEqual(c.choose((.5,.5,.5),(-1,2,3)).lower,-1+1e-9)
    def test_alpha_spending(self):
        self.assertLess(sum(.05/(i*(i+1)) for i in range(1,10000)),.05)
    def test_no_double_count(self):
        g=GridBayes(5,4,.5);g.update((.3,.4,.5))
        n=g.n;w=g.weights()
        a=weighted_gain(g,(.2,.5,.7),(2,-1,1))
        self.assertAlmostEqual(a,dot(w,(.4,-.5,.7))/dot(w,(.2,.5,.7)))
        self.assertEqual(g.n,n);self.assertEqual(w,g.weights())
if __name__=="__main__":unittest.main()
