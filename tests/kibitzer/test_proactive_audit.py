import importlib.util
import pathlib
import unittest
spec=importlib.util.spec_from_file_location("audit",pathlib.Path(__file__).resolve().parents[2]/"scripts/kibitzer_proactive_audit.py")
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
class Audit(unittest.TestCase):
    def test_flag_and_coverage(self):
        x=module.audit({"hands":[{"entries":[{"action":"BET/RAISE","phase":"Turn","autoplay":{
            "strategyP0":{"empiricalV8":{"probe":{"valid":True,"deltaHigh":-1,"deltaLow":-20}}}}}]}],
            "tournaments":[{"place":9},{"place":0},{"place":1}]})
        self.assertEqual(x["flags"][0]["kind"],"negative-probe-bet")
        self.assertEqual(x["coverage"]["valid_probe"],1)
        self.assertEqual(x["lowFinishCount"],1)
    def test_empty(self):
        self.assertEqual(module.audit({})["flags"],[])
