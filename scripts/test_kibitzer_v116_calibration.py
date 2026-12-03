import itertools
import math
import unittest
from kibitzer_v116_calibration import *

class CalibrationTests(unittest.TestCase):
    def test_exact_dirichlet_allocation_oracle(self):
        observations=[(.2,.6,.4),(.7,.1,.3),(.4,.5,.9),(.6,.4,.2)]
        model=BayesMixture()
        for l in observations:model.update(l)
        masses=[];weights=[]
        n=len(observations)
        for a in itertools.product(range(K),repeat=n):
            counts=[a.count(i) for i in range(K)]
            # Integral of product w_i^count under uniform Dirichlet.
            p=math.factorial(K-1)/math.factorial(n+K-1)
            for k in counts:p*=math.factorial(k)
            for j,i in enumerate(a):p*=observations[j][i]
            masses.append(p)
            weights.append(tuple((k+1)/(n+K) for k in counts))
        z=sum(masses)
        self.assertAlmostEqual(math.exp(model.log_evidence),z,places=13)
        for i,v in enumerate(model.weights()):
            self.assertAlmostEqual(v,sum(p*w[i] for p,w in zip(masses,weights))/z,places=13)
    def test_uninformative(self):
        b=BayesMixture()
        for _ in range(10):b.update((.2,.2,.2))
        for w in b.weights():self.assertAlmostEqual(w,1/3)
    def test_unsupported(self):
        h=History([[(0,0,0),(1,1,1)]])
        h.update(0,0)
        self.assertTrue(h.unsupported)
        self.assertIsNone(g2(h,(.5,.5,.5),(1,2,3)))
        self.assertEqual(robust(h,(.5,.5,.5),(1,2,3)).status,"unsupported")
    def test_no_double_count(self):
        h=History([[(.8,.2,.5),(.2,.8,.5)]])
        h.update(0,0)
        old=h.bayes.weights()
        expected=dot(old,[.2*1,.8*(-1),.5*2])/dot(old,(.2,.8,.5))
        self.assertAlmostEqual(g2(h,(.2,.8,.5),(1,-1,2)),expected)
        self.assertEqual(h.bayes.weights(),old)
        self.assertEqual(h.bayes.n,1)
    def test_no_evidence_is_maximin(self):
        h=History([[(.8,.2,.5),(.2,.8,.5)]])
        b=robust(h,(.1,.4,.8),(2,-3,1))
        self.assertLessEqual(b.lower,-3+1e-9)
        self.assertLessEqual(b.upper,-3+1e-9)
    def test_certificates_against_grid(self):
        h=History([[(.9,.2,.5),(.1,.8,.5)]])
        for i in range(40):h.update(0,int(i%10==0))
        lik=(.2,.8,.5);delta=(3,-2,.1)
        b=robust(h,lik,delta,.05)
        target=h.threshold(.05)
        vals=[]
        for i in range(101):
            for j in range(101-i):
                w=(i/100,j/100,(100-i-j)/100)
                if h.likelihood(w)>=target:vals.append(dot(w,[x*y for x,y in zip(lik,delta)])/dot(w,lik))
        self.assertTrue(vals)
        self.assertLessEqual(b.lower,min(vals)+1e-8)
        if b.status in ("certified","positive-certified"):self.assertGreaterEqual(b.upper,b.lower-1e-8)
        self.assertTrue(all(v>b.lower-1e-8 for v in vals))
    def test_empty_model_family(self):
        h=History([[(.001,.002,.003),(.999,.998,.997)]])
        for _ in range(20):h.update(0,0)
        self.assertEqual(robust(h,(.1,.2,.3),(1,2,3)).status,"empty")
    def test_structural_no_information(self):
        h=History([[(.5,.5,.5),(.5,.5,.5)]])
        for _ in range(15):h.update(0,0)
        b=robust(h,(.5,.5,.5),(-1,2,3))
        self.assertLessEqual(b.lower,-1+1e-9)
if __name__=="__main__":unittest.main()
