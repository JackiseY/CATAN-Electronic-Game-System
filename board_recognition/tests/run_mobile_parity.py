"""Compare Python with the existing App native runner, without writing into App.

Run from board_recognition: .venv/bin/python -B tests/run_mobile_parity.py
Expected labels below are inherited assistant visual development annotations,
not independently user-approved ground truth or a held-out accuracy benchmark.
"""

import hashlib
import json
import subprocess
import sys
from pathlib import Path

import cv2
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from catan_cv.io_utils import read_image, write_json  # noqa: E402
from catan_cv.number_recognition import NumberRecognizer  # noqa: E402
from catan_cv.pipeline import run_image  # noqa: E402

TERRAIN1 = (
    ["mountains"] * 3
    + ["forest"] * 4
    + ["pasture"] * 3
    + ["desert", "pasture"]
    + ["fields"] * 3
    + ["hills", "fields", "hills", "hills"]
)
NUMBER1 = [5, 9, 11, 10, 12, 4, 9, 6, 6, 8, None, 10, 3, 5, 2, 8, 4, 11, 3]
TERRAIN5 = [
    "hills",
    "mountains",
    "pasture",
    "mountains",
    "fields",
    "fields",
    "forest",
    "pasture",
    "forest",
    "hills",
    "desert",
    "pasture",
    "fields",
    "mountains",
    "fields",
    "forest",
    "forest",
    "pasture",
    "hills",
]
NUMBER5 = [4, 3, 6, 9, 10, 8, 11, 11, 8, 2, None, 6, 4, 5, 3, 9, 10, 5, 12]


def main():
    out = ROOT / "outputs/desktop_sync/parity"
    out.mkdir(parents=True, exist_ok=True)
    photos = ROOT / "testing_images/our_board"
    cases = [
        ("empty_" + p.stem, p, TERRAIN1, [None] * 19)
        for p in sorted((photos / "board_no_number").glob("*.jpeg"))
    ]
    for p in sorted((photos / "with_number").iterdir()):
        if p.suffix.lower() not in (".jpg", ".jpeg", ".png"):
            continue
        terrain, numbers = (
            (TERRAIN1, NUMBER1)
            if p.stem == "number1"
            else (TERRAIN5, NUMBER5)
            if p.stem in ("number2", "number5")
            else (None, None)
        )
        cases.append((p.stem, p, terrain, numbers))
    source = read_image(photos / "with_number/number5.jpg")
    source = cv2.resize(
        source, None, fx=2000 / max(source.shape[:2]), fy=2000 / max(source.shape[:2])
    )

    def clip(x):
        return np.clip(x, 0, 255).astype(np.uint8)

    variants = {
        "dim": clip(source * 0.65),
        "bright": clip(source * 1.1 + 8),
        "warm": clip(source * np.array([0.85, 1, 1.1])),
        "cool": clip(source * np.array([1.1, 1, 0.85])),
        "shadow": clip(source * np.linspace(0.6, 1, source.shape[1])[None, :, None]),
        "small_1600": cv2.resize(source, None, fx=0.8, fy=0.8),
        "small_1000": cv2.resize(source, None, fx=0.5, fy=0.5),
        "blur": cv2.GaussianBlur(source, (5, 5), 0.9),
        "jpeg_55": source,
        "rotated_90": cv2.rotate(source, cv2.ROTATE_90_CLOCKWISE),
    }
    for name, image in variants.items():
        path = out / (name + ".jpg")
        cv2.imwrite(
            str(path),
            image,
            [cv2.IMWRITE_JPEG_QUALITY, 55 if name == "jpeg_55" else 95],
        )
        cases.append((name, path, TERRAIN5, NUMBER5))
    rows = []
    reader = NumberRecognizer()
    crop_count, crop_differences = 0, []
    for name, path, terrains, numbers in cases:
        native_out = out / "native" / name
        process = subprocess.run(
            [str(ROOT / "App/.build/native_runner"), str(path), "-", str(native_out)],
            cwd=ROOT / "App",
            capture_output=True,
            text=True,
        )
        row = {
            "case": name,
            "image": str(path.relative_to(ROOT)),
            "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        }
        try:
            desktop = run_image(path, out / "python" / name, recognize=True)
        except ValueError as exc:
            row["python_rejected"] = str(exc)
            desktop = None
        if process.returncode:
            row["native_rejected"] = process.stderr.strip()
        elif desktop is not None:
            native = json.loads((native_out / "result.json").read_text())
            pairs = list(zip(desktop["tiles"], native["tiles"], strict=True))
            row.update(
                python_mode=desktop["calibration"]["mode"],
                native_mode=native["calibration_mode"],
                terrain_agreement=sum(a["terrain"] == b["terrain"] for a, b in pairs),
                number_agreement_including_null=sum(
                    a["number"] == b["number"] for a, b in pairs
                ),
                token_agreement=sum(
                    (a["token"]["status"] == "detected") == b["token_detected"]
                    for a, b in pairs
                ),
                occlusion_agreement=sum(
                    a["occlusion"]["possible"] == b["possible_occlusion"]
                    for a, b in pairs
                ),
                accepted_numbers=sum(a["number"] is not None for a, b in pairs),
                seconds=desktop["processing_seconds"],
                differences=[
                    {
                        "id": a["tile_id"],
                        "python": [a["terrain"], a["number"]],
                        "native": [b["terrain"], b["number"]],
                    }
                    for a, b in pairs
                    if (a["terrain"], a["number"]) != (b["terrain"], b["number"])
                ],
            )
            # Identical native PNG crops isolate decision logic from differences
            # in OpenCV 4.12/5.0 registration and circle detection.
            for tile in native["tiles"]:
                crop_path = native_out / (tile["tile_id"] + "_token.png")
                if crop_path.exists():
                    actual, _, _ = reader.recognize(cv2.imread(str(crop_path)))
                    crop_count += 1
                    if actual["number"] != tile["number"]:
                        crop_differences.append(
                            {
                                "case": name,
                                "tile": tile["tile_id"],
                                "python": actual["number"],
                                "native": tile["number"],
                            }
                        )
            if terrains is not None:
                row["terrain_matches_development_labels"] = sum(
                    t["terrain"] == v
                    for t, v in zip(desktop["tiles"], terrains, strict=True)
                )
                row["visible_numbers_matching_development_labels"] = sum(
                    t["number"] == v
                    for t, v in zip(desktop["tiles"], numbers, strict=True)
                    if v is not None
                )
                row["wrong_accepted_numbers"] = [
                    t["tile_id"]
                    for t, v in zip(desktop["tiles"], numbers, strict=True)
                    if t["number"] is not None and t["number"] != v
                ]
        rows.append(row)
        print(
            json.dumps({k: v for k, v in row.items() if k not in ("sha256", "image")}),
            flush=True,
        )
    report = {
        "interpretation": __doc__,
        "python_opencv": cv2.__version__,
        "cases": rows,
        "identical_native_token_crops": crop_count,
        "identical_crop_differences": crop_differences,
    }
    write_json(out / "summary.json", report)
    assert not crop_differences, "Digit decisions differ on identical token pixels."
    for row in rows:
        if "python_rejected" in row or "native_rejected" in row:
            assert "python_rejected" in row and "native_rejected" in row, row
        else:
            assert row["terrain_agreement"] == 19, row
            # Document, rather than hide, small backend-dependent differences on
            # stress photos. Primary source photos must match every prediction.
            if row["case"] in ("cool", "shadow", "blur"):
                assert row["number_agreement_including_null"] >= 18, row
            else:
                assert row["number_agreement_including_null"] == 19, row
    assert all(not r.get("wrong_accepted_numbers") for r in rows), (
        "A wrong number was accepted on a development case."
    )
    for row in rows:
        if row["case"] in ("number1", "number2", "number5"):
            assert (
                row["terrain_matches_development_labels"] == 19
                and row["visible_numbers_matching_development_labels"] == 18
            )


if __name__ == "__main__":
    main()
