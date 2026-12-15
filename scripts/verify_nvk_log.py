#!/usr/bin/env python3
"""Strictly validate a FogNX Switch NVK execution log."""
import argparse
import re
from pathlib import Path


def verify_text(text: str) -> list[str]:
    errors = []
    patterns = {
        "TRANSFER": r"^TRANSFER=(PASS|FAIL)$",
        "COMPUTE": r"^COMPUTE=(PASS|FAIL|SKIPPED)$",
        "RESULT": r"^RESULT=(PASS|FAIL|CANCELLED)$",
    }
    matches = {key: re.findall(pattern, text, re.MULTILINE)
               for key, pattern in patterns.items()}

    # A user can cancel before the probe starts. That path intentionally
    # writes only RESULT=CANCELLED; it must not be mistaken for a malformed
    # or successful hardware run.
    if matches["RESULT"] == ["CANCELLED"]:
        if matches["TRANSFER"] or matches["COMPUTE"]:
            errors.append("cancelled run must not contain transfer/compute status")
        if re.search(r"^(stage=|fence_result=|verified_words=|candidate=|selected=)",
                     text, re.MULTILINE):
            errors.append("cancelled run unexpectedly contains GPU execution records")
        return errors

    values = {}
    for key, found in matches.items():
        if len(found) != 1:
            errors.append(f"{key}: expected exactly one status line, found {len(found)}")
        else:
            values[key] = found[0]

    transfer = values.get("TRANSFER")
    compute = values.get("COMPUTE")
    result = values.get("RESULT")

    # Mirror the probe's control flow: compute runs only after a successful
    # transfer. Reject status triples that the native program cannot produce.
    if transfer == "FAIL":
        if compute != "SKIPPED" or result != "FAIL":
            errors.append("failed transfer requires COMPUTE=SKIPPED and RESULT=FAIL")
        if re.search(r"^stage=compute$", text, re.MULTILINE):
            errors.append("compute stage must not run after a failed transfer")
    elif transfer == "PASS":
        if compute == "SKIPPED":
            errors.append("successful transfer must be followed by a compute attempt")
        if compute in ("PASS", "FAIL") and result != compute:
            errors.append("RESULT must match the compute outcome after successful transfer")

    if transfer == "PASS":
        if len(re.findall(r"^fence_result=0$", text, re.MULTILINE)) < 1:
            errors.append("successful transfer requires a successful fence wait")
        if len(re.findall(r"^verified_words=1024 coherent=[01]$", text, re.MULTILINE)) < 1:
            errors.append("successful transfer requires a complete 1024-word readback")
        if not re.search(r"^selected=.+ driver=\d+ queue=\d+$", text, re.MULTILINE):
            errors.append("missing selected NVIDIA device record")
        if not re.search(r"^candidate=.+ vendor=0x10de type=\d+ api=\d+$", text, re.MULTILINE):
            errors.append("missing NVIDIA vendor identification")

    if values.get("TRANSFER") == "PASS" and values.get("COMPUTE") == "PASS":
        if values.get("RESULT") != "PASS":
            errors.append("successful stages require RESULT=PASS")
        if len(re.findall(r"^verified_words=1024 coherent=[01]$", text, re.MULTILINE)) != 2:
            errors.append("expected two verified 1024-word readbacks")
        if len(re.findall(r"^fence_result=0$", text, re.MULTILINE)) != 2:
            errors.append("expected two successful fence waits")
        if not re.search(r"^selected=.+ driver=\d+ queue=\d+$", text, re.MULTILINE):
            errors.append("missing selected NVIDIA device record")
        if not re.search(r"^candidate=.+ vendor=0x10de type=\d+ api=\d+$", text, re.MULTILINE):
            errors.append("missing NVIDIA vendor identification")
        if "mismatch=" in text or "gpu_completion_unconfirmed_resources_retained" in text:
            errors.append("log contains a GPU verification or completion failure")
    elif values.get("RESULT") == "PASS":
        errors.append("RESULT=PASS requires both TRANSFER=PASS and COMPUTE=PASS")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="NVK execution log copied from the Switch SD card")
    args = parser.parse_args()
    try:
        content = args.log.read_text(encoding="utf-8")
    except OSError as exc:
        parser.error(f"cannot read {args.log}: {exc}")
    errors = verify_text(content)
    if errors:
        for error in errors:
            print(f"FAIL: {error}")
        return 1
    print("PASS: log is internally consistent with the reported NVK outcome")
    print("This validates log consistency only; it does not authenticate log provenance or hardware.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
