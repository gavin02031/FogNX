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

    # A user can cancel before the probe starts; no GPU stage may have begun.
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

    # Associate evidence with the stage that produced it. Aggregate counts are
    # insufficient: two compute readbacks must never be allowed to stand in for
    # a missing transfer readback (or vice versa).
    stage_matches = list(re.finditer(r"^stage=(transfer|compute)$", text, re.MULTILINE))
    stages = [match.group(1) for match in stage_matches]
    expected_stages = (["transfer"] if transfer in ("PASS", "FAIL") else [])
    if transfer == "PASS" and compute in ("PASS", "FAIL"):
        expected_stages.append("compute")
    if stages != expected_stages:
        errors.append(f"stage trace mismatch: expected {expected_stages}, found {stages}")

    blocks = {}
    for index, match in enumerate(stage_matches):
        end = stage_matches[index + 1].start() if index + 1 < len(stage_matches) else len(text)
        blocks[match.group(1)] = text[match.end():end]

    # Compute is only entered after a successful transfer.
    if transfer == "FAIL":
        if compute != "SKIPPED" or result != "FAIL":
            errors.append("failed transfer requires COMPUTE=SKIPPED and RESULT=FAIL")
    elif transfer == "PASS":
        if compute == "SKIPPED":
            errors.append("successful transfer must be followed by a compute attempt")
        if compute in ("PASS", "FAIL") and result != compute:
            errors.append("RESULT must match the compute outcome after successful transfer")

    def require_stage_evidence(name: str, block: str) -> None:
        if len(re.findall(r"^fence_result=0$", block, re.MULTILINE)) != 1:
            errors.append(f"{name} stage requires exactly one successful fence wait")
        if len(re.findall(r"^verified_words=1024 coherent=[01]$", block, re.MULTILINE)) != 1:
            errors.append(f"{name} stage requires exactly one complete 1024-word readback")
        if "mismatch=" in block or "gpu_completion_unconfirmed_resources_retained" in block:
            errors.append(f"{name} stage contains a GPU verification or completion failure")

    selected_records = {}

    def require_nvidia_device(name: str, block: str) -> None:
        # Match the complete selected-properties record emitted by main.c.
        selected = re.findall(
            r"^selected=(.*?) vendor=0x([0-9a-fA-F]+) type=(\d+) "
            r"driver=(\d+) api=(\d+) queue=(\d+)$",
            block, re.MULTILINE)
        if len(selected) != 1:
            errors.append(f"{name} stage requires exactly one selected NVIDIA device record")
            return

        selected_name, vendor, device_type, driver, api, _queue = selected[0]
        selected_records[name] = (selected_name, vendor.lower(), device_type, driver, api)
        if int(vendor, 16) != 0x10DE or int(device_type) not in (1, 2):
            errors.append(f"{name} selected device is not an integrated or discrete NVIDIA GPU")
            return

        # Match name, vendor, type and API version against enumeration.
        candidates = re.findall(
            r"^candidate=(.*?) vendor=0x([0-9a-fA-F]+) type=(\d+) api=(\d+)$",
            block, re.MULTILINE)
        matching = [candidate for candidate in candidates
                    if candidate[0] == selected_name
                    and int(candidate[1], 16) == int(vendor, 16)
                    and candidate[2] == device_type
                    and candidate[3] == api]
        if not matching:
            errors.append(
                f"{name} selected device does not match a reported NVIDIA candidate")

    if transfer == "PASS":
        transfer_block = blocks.get("transfer", "")
        require_stage_evidence("transfer", transfer_block)
        require_nvidia_device("transfer", transfer_block)

    if transfer == "PASS" and compute == "PASS":
        compute_block = blocks.get("compute", "")
        require_stage_evidence("compute", compute_block)
        require_nvidia_device("compute", compute_block)
        if ("transfer" in selected_records and "compute" in selected_records
                and selected_records["transfer"] != selected_records["compute"]):
            errors.append("transfer and compute stages selected different NVIDIA devices or drivers")

    if transfer == "PASS" and compute == "PASS" and result != "PASS":
        errors.append("successful stages require RESULT=PASS")
    elif result == "PASS" and (transfer != "PASS" or compute != "PASS"):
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
