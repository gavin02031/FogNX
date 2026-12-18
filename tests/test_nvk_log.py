import sys
import unittest
from pathlib import Path

# The workflow executes this file directly (python3 tests/test_nvk_log.py),
# which puts tests/ rather than the repository root on sys.path.
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from scripts.verify_nvk_log import verify_text


GOOD = """stage=transfer
candidate=Switch NVIDIA vendor=0x10de type=2 api=4194304
selected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194304 queue=0
fence_result=0
verified_words=1024 coherent=1
TRANSFER=PASS
stage=compute
candidate=Switch NVIDIA vendor=0x10de type=2 api=4194304
selected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194304 queue=0
fence_result=0
verified_words=1024 coherent=1
COMPUTE=PASS
RESULT=PASS
"""


class NVKLogTests(unittest.TestCase):
    def test_accepts_complete_success_log(self):
        self.assertEqual(verify_text(GOOD), [])

    def test_accepts_user_cancel_before_probe(self):
        self.assertEqual(verify_text("RESULT=CANCELLED\n"), [])

    def test_rejects_cancelled_log_with_gpu_activity(self):
        bad = "stage=transfer\nRESULT=CANCELLED\n"
        self.assertTrue(any("GPU execution records" in e for e in verify_text(bad)))

    def test_rejects_missing_compute_readback(self):
        bad = GOOD.replace("verified_words=1024 coherent=1\nCOMPUTE=PASS", "COMPUTE=PASS")
        self.assertTrue(any("compute stage requires exactly one complete" in e for e in verify_text(bad)))

    def test_rejects_pass_without_both_stages(self):
        bad = GOOD.replace("TRANSFER=PASS", "TRANSFER=FAIL")
        self.assertTrue(verify_text(bad))

    def test_rejects_failed_fence(self):
        bad = GOOD.replace("fence_result=0", "fence_result=2", 1)
        self.assertTrue(any("transfer stage requires exactly one successful fence" in e for e in verify_text(bad)))

    def test_rejects_duplicate_status(self):
        self.assertTrue(any("exactly one" in e for e in verify_text(GOOD + "RESULT=PASS\n")))

    def test_accepts_transfer_failure_with_compute_skipped(self):
        log = "stage=transfer\nTRANSFER=FAIL\nCOMPUTE=SKIPPED\nRESULT=FAIL\n"
        self.assertEqual(verify_text(log), [])

    def test_rejects_compute_failure_after_transfer_failure(self):
        log = "stage=transfer\nTRANSFER=FAIL\nCOMPUTE=FAIL\nRESULT=FAIL\n"
        self.assertTrue(any("failed transfer requires" in e for e in verify_text(log)))

    def test_rejects_skipped_compute_after_successful_transfer(self):
        log = GOOD.replace("COMPUTE=PASS", "COMPUTE=SKIPPED").replace("RESULT=PASS", "RESULT=FAIL")
        self.assertTrue(any("successful transfer must be followed" in e for e in verify_text(log)))

    def test_rejects_successful_transfer_without_readback(self):
        log = GOOD.replace("verified_words=1024 coherent=1\nTRANSFER=PASS", "TRANSFER=PASS", 1)
        self.assertTrue(any("transfer stage requires exactly one complete" in e for e in verify_text(log)))

    def test_accepts_compute_failure_without_success_evidence(self):
        log = "stage=transfer\ncandidate=Switch NVIDIA vendor=0x10de type=2 api=4194304\nselected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194304 queue=0\nfence_result=0\nverified_words=1024 coherent=1\nTRANSFER=PASS\nstage=compute\nCOMPUTE=FAIL\nRESULT=FAIL\n"
        self.assertEqual(verify_text(log), [])

    def test_rejects_result_pass_when_compute_failed(self):
        log = GOOD.replace("COMPUTE=PASS", "COMPUTE=FAIL")
        self.assertTrue(any("RESULT must match" in e for e in verify_text(log)))

    def test_rejects_missing_transfer_stage_record(self):
        log = GOOD.replace("stage=transfer\n", "", 1)
        self.assertTrue(any("stage trace mismatch" in e for e in verify_text(log)))

    def test_rejects_duplicate_compute_stage_record(self):
        log = GOOD.replace("stage=compute\n", "stage=compute\nstage=compute\n", 1)
        self.assertTrue(any("stage trace mismatch" in e for e in verify_text(log)))

    def test_rejects_compute_stage_when_transfer_failed(self):
        log = "stage=transfer\nstage=compute\nTRANSFER=FAIL\nCOMPUTE=SKIPPED\nRESULT=FAIL\n"
        self.assertTrue(any("stage trace mismatch" in e for e in verify_text(log)))

    def test_rejects_compute_evidence_substituting_for_transfer(self):
        # Two good-looking readbacks in compute must not satisfy transfer.
        log = GOOD.replace("fence_result=0\nverified_words=1024 coherent=1\nTRANSFER=PASS",
                           "TRANSFER=PASS", 1)
        self.assertTrue(any("transfer stage requires exactly one" in e for e in verify_text(log)))

    def test_rejects_transfer_evidence_substituting_for_compute(self):
        log = GOOD.replace("fence_result=0\nverified_words=1024 coherent=1\nCOMPUTE=PASS",
                           "COMPUTE=PASS", 1)
        self.assertTrue(any("compute stage requires exactly one" in e for e in verify_text(log)))


    def test_rejects_compute_success_without_device_identity(self):
        prefix, compute = GOOD.split("stage=compute", 1)
        log = prefix + "stage=compute" + compute.replace("candidate=Switch NVIDIA vendor=0x10de type=2 api=4194304", "", 1).replace("selected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194304 queue=0", "", 1)
        self.assertTrue(any("compute stage requires exactly one selected NVIDIA device" in e
                            or "compute stage is missing NVIDIA vendor" in e
                            for e in verify_text(log)))

    def test_rejects_compute_success_on_different_device(self):
        log = GOOD.replace("selected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194304 queue=0",
                           "selected=Different NVIDIA vendor=0x10de type=2 driver=2 api=4194304 queue=0", 1)
        self.assertTrue(any("selected different NVIDIA devices or drivers" in e
                            for e in verify_text(log)))

    def test_rejects_api_identity_change_between_stages(self):
        log = GOOD.replace(
            "stage=compute\\ncandidate=Switch NVIDIA vendor=0x10de type=2 api=4194304\\nselected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194304",
            "stage=compute\\ncandidate=Switch NVIDIA vendor=0x10de type=2 api=4194305\\nselected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194305", 1)
        self.assertTrue(any("selected different NVIDIA devices or drivers" in e
                            for e in verify_text(log)))

    def test_rejects_selected_device_not_in_nvidia_candidates(self):
        log = GOOD.replace("selected=Switch NVIDIA", "selected=Other Adapter", 1)
        self.assertTrue(any("does not match a reported NVIDIA candidate" in e
                            for e in verify_text(log)))

    def test_rejects_cpu_nvidia_candidate_as_selected_gpu(self):
        log = GOOD.replace("type=2 api=4194304", "type=4 api=4194304", 1)
        self.assertTrue(any("does not match a reported NVIDIA candidate" in e
                            for e in verify_text(log)))

    def test_rejects_selected_non_nvidia_vendor(self):
        log = GOOD.replace("selected=Switch NVIDIA vendor=0x10de",
                           "selected=Switch NVIDIA vendor=0x1002", 1)
        self.assertTrue(any("not an integrated or discrete NVIDIA GPU" in e for e in verify_text(log)))


    def test_rejects_selected_other_device_type(self):
        log = GOOD.replace("selected=Switch NVIDIA vendor=0x10de type=2",
                           "selected=Switch NVIDIA vendor=0x10de type=0", 1)
        self.assertTrue(any("not an integrated or discrete NVIDIA GPU" in e
                            for e in verify_text(log)))

    def test_rejects_selected_virtual_gpu_type(self):
        log = GOOD.replace("selected=Switch NVIDIA vendor=0x10de type=2",
                           "selected=Switch NVIDIA vendor=0x10de type=3", 1)
        self.assertTrue(any("not an integrated or discrete NVIDIA GPU" in e
                            for e in verify_text(log)))

    def test_rejects_candidate_other_device_type(self):
        log = GOOD.replace("candidate=Switch NVIDIA vendor=0x10de type=2",
                           "candidate=Switch NVIDIA vendor=0x10de type=0", 1)
        self.assertTrue(any("does not match a reported NVIDIA candidate" in e
                            for e in verify_text(log)))

    def test_rejects_candidate_virtual_gpu_type(self):
        log = GOOD.replace("candidate=Switch NVIDIA vendor=0x10de type=2",
                           "candidate=Switch NVIDIA vendor=0x10de type=3", 1)
        self.assertTrue(any("does not match a reported NVIDIA candidate" in e
                            for e in verify_text(log)))

    def test_rejects_selected_cpu_device_type(self):
        log = GOOD.replace("selected=Switch NVIDIA vendor=0x10de type=2",
                           "selected=Switch NVIDIA vendor=0x10de type=4", 1)
        self.assertTrue(any("not an integrated or discrete NVIDIA GPU" in e for e in verify_text(log)))

    def test_rejects_selected_api_not_matching_candidate(self):
        log = GOOD.replace("selected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194304",
                           "selected=Switch NVIDIA vendor=0x10de type=2 driver=1 api=4194305", 1)
        self.assertTrue(any("does not match a reported NVIDIA candidate" in e
                            for e in verify_text(log)))


if __name__ == "__main__":
    unittest.main()
