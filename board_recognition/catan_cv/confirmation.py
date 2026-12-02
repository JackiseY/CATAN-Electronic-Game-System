"""Human-reviewed controller export using the same rules and wire format as iOS."""

import csv
import json
import uuid
from collections import Counter
from pathlib import Path

from .hex_grid import make_grid
from .validation import NUMBER_COUNTS, TERRAIN_COUNTS, inventory_issue

IDS = [t["tile_id"] for t in make_grid()]


def confirmation_issues(tiles, robber, orientation_confirmed, reviewed):
    if len(tiles) != 19 or {t["id"] for t in tiles} != set(IDS):
        return ["The board must contain 19 unique standard tile IDs."]
    issues = []
    if not orientation_confirmed:
        issues.append(
            "Confirm the top row and physical orientation using the calibration overlay."
        )
    if robber not in IDS:
        issues.append("Select the Robber tile after checking the photograph.")
    bad_terrain = [t["id"] for t in tiles if t["terrain"] not in TERRAIN_COUNTS]
    if bad_terrain:
        issues.append(
            "Terrain error: no valid selection for " + ", ".join(bad_terrain) + "."
        )
    bad_numbers = [
        t["id"]
        for t in tiles
        if (
            t["number"] is not None
            if t["terrain"] == "desert"
            else type(t["number"]) is not int or t["number"] not in NUMBER_COUNTS
        )
    ]
    if bad_numbers:
        issues.append(
            "Token error: check "
            + ", ".join(bad_numbers)
            + ". Select a number, or No number for Desert."
        )
    remaining = set(IDS) - reviewed
    if remaining:
        issues.append(f"Review {len(remaining)} remaining tile(s).")
    for title, counts, expected in [
        (
            "Terrain",
            Counter(t["terrain"] for t in tiles if t["terrain"] is not None),
            TERRAIN_COUNTS,
        ),
        (
            "Token",
            Counter(t["number"] for t in tiles if t["number"] is not None),
            NUMBER_COUNTS,
        ),
    ]:
        issue = inventory_issue(title, counts, expected)
        if issue:
            issues.append(issue)
    return issues


def confirm_result(
    result_path,
    output,
    review_path=None,
    robber=None,
    orientation_confirmed=False,
    all_reviewed=False,
):
    result_path, output = Path(result_path), Path(output)
    if output.suffix.lower() != ".json":
        raise ValueError("Export filename must end with .json.")
    protected = {result_path.resolve()}
    if review_path:
        protected.add(Path(review_path).resolve())
    if output.resolve() in protected:
        raise ValueError(
            "Export must use a different file from predictions and review input."
        )
    result = json.loads(result_path.read_text())
    tiles = [
        {"id": t["tile_id"], "terrain": t["terrain"], "number": t["number"]}
        for t in result["tiles"]
    ]
    by_id = {t["id"]: t for t in tiles}
    reviewed, robber_choices, seen = set(), [], set()
    if review_path:
        with Path(review_path).open(newline="", encoding="utf-8-sig") as handle:
            for row in csv.DictReader(handle):
                tile_id = row["tile_id"]
                if tile_id in seen or tile_id not in by_id:
                    raise ValueError(
                        "Review CSV contains duplicate or unknown tile IDs."
                    )
                seen.add(tile_id)
                terrain = row.get("verified_terrain", "").strip().lower()
                number = row.get("verified_number", "").strip().lower()
                if terrain:
                    if terrain not in TERRAIN_COUNTS:
                        raise ValueError(
                            f"Terrain error: invalid selection for {tile_id}."
                        )
                    by_id[tile_id]["terrain"] = terrain
                if number:
                    if number in ("null", "none"):
                        by_id[tile_id]["number"] = None
                    elif number.isdigit() and int(number) in NUMBER_COUNTS:
                        by_id[tile_id]["number"] = int(number)
                    else:
                        raise ValueError(f"Token error: invalid number for {tile_id}.")
                flag = row.get("verified_robber", "").strip().lower()
                if flag not in ("", "yes", "no"):
                    raise ValueError("verified_robber must be yes, no, or blank.")
                if flag == "yes":
                    robber_choices.append(tile_id)
                if row.get("verified", "").strip().lower() == "yes":
                    reviewed.add(tile_id)
    if len(robber_choices) > 1:
        raise ValueError("Select exactly one Robber tile.")
    if robber_choices:
        if robber and robber != robber_choices[0]:
            raise ValueError("Robber selection conflicts with the review CSV.")
        robber = robber_choices[0]
    if all_reviewed:
        reviewed = set(IDS)  # Explicit user attestation, never automatic approval.
    issues = confirmation_issues(tiles, robber, orientation_confirmed, reviewed)
    if issues:
        raise ValueError("\n".join(issues))
    ordered = [by_id[tile_id] for tile_id in IDS]
    wire = {
        "schema": "board_config_v1",
        "board_id": str(uuid.uuid4()).upper(),
        "revision": 1,
        "layout": "standard19",
        "orientation": "user_anchor_v1",
        "robber_tile_id": robber,
        "tiles": ordered,
    }
    payload = json.dumps(wire, indent=2, sort_keys=True, allow_nan=False) + "\n"
    if len(payload.encode()) > 8192:
        raise ValueError("Configuration exceeds the 8 KiB payload limit.")
    # All validation precedes writing. Failed attempts leave existing exports intact.
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = output.with_name(output.name + "." + uuid.uuid4().hex + ".tmp")
    try:
        temporary.write_text(payload, encoding="utf-8")
        temporary.replace(output)
    finally:
        temporary.unlink(missing_ok=True)
    return wire
