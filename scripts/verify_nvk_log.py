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
    values = {}
    for key, pattern in patterns.items():
        matches = re.findall(pattern, text, re.MULTILINE)
        if len(matches) != 1:
            errors.append(f"{key}: expected exactly one status line, found {len(matches)}")
        else:
            values[key] = matches[0]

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
    print("PASS: log is internally consistent with a completed NVIDIA transfer and compute test")
    print("This validates log consistency only; it does not authenticate log provenance or hardware.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
