"""Regression checks for failures fixed in the phone implementation."""

import copy
import json
import tempfile
import unittest
from pathlib import Path

import cv2
import numpy as np
from test_cv import synthetic_board

from catan_cv.board_detection import CalibrationError
from catan_cv.calibration import calibrate
from catan_cv.calibration_checks import validate_board_content
from catan_cv.confirmation import IDS, confirm_result, confirmation_issues
from catan_cv.hex_grid import SIZE, outer_vertices
from catan_cv.io_utils import read_image
from catan_cv.terrain_recognition import TerrainRecognizer
from catan_cv.validation import (
    NUMBER_COUNTS,
    TERRAIN_COUNTS,
)

ROOT = Path(__file__).resolve().parents[1]


class CalibrationRegressionTests(unittest.TestCase):
    def test_blue_polygon_without_hexes_is_rejected(self):
        image = np.full((SIZE, SIZE, 3), 220, np.uint8)
        cv2.fillConvexPoly(
            image, np.rint(outer_vertices()).astype(np.int32), (180, 80, 20)
        )
        with self.assertRaisesRegex(CalibrationError, "correct board"):
            calibrate(image, frame_reference=False)

    def test_manual_centers_midpoints_and_shift_are_rejected(self):
        image = synthetic_board()
        for radius, shift, offset in [(270, 0, 0), (430, 0, 30), (500, 70, 0)]:
            with self.subTest(radius=radius, shift=shift, offset=offset):
                angles = np.deg2rad(np.array([240, 300, 0, 60, 120, 180]) + offset)
                points = np.c_[
                    550 + shift + radius * np.cos(angles), 550 + radius * np.sin(angles)
                ]
                with self.assertRaises(CalibrationError):
                    calibrate(
                        image,
                        manual={
                            "source_points": points.tolist(),
                            "canonical_points": outer_vertices().tolist(),
                        },
                        frame_reference=False,
                    )

    def test_counterclockwise_and_crossed_corners_rejected(self):
        for points in (outer_vertices()[::-1], outer_vertices()[[0, 2, 1, 3, 4, 5]]):
            with self.assertRaises(CalibrationError):
                calibrate(
                    synthetic_board(),
                    manual={
                        "source_points": points.tolist(),
                        "canonical_points": outer_vertices().tolist(),
                    },
                    frame_reference=False,
                )

    def test_optional_frame_crop_allowed_but_harbor_and_land_crop_rejected(self):
        image = synthetic_board()
        valid = np.full((SIZE, SIZE), 255, np.uint8)
        valid[:, 1000:] = 0
        details = validate_board_content(image, valid, "automatic_frame")
        self.assertTrue(details["frame_clipped"])
        self.assertTrue(details["harbor_regions_complete"])
        valid[:] = 255
        cv2.circle(valid, (475, 151), 5, 0, -1)
        with self.assertRaisesRegex(CalibrationError, "harbor label"):
            validate_board_content(image, valid, "automatic_frame")
        valid[:] = 255
        valid[500:600, 500:600] = 0
        with self.assertRaisesRegex(CalibrationError, "Land hexes"):
            validate_board_content(image, valid, "automatic_frame")

    def test_manual_refinement_preserves_starting_corner(self):
        source = ROOT / "testing_images/our_board/with_number/number5.jpg"
        if not source.exists():
            self.skipTest("Development photograph unavailable.")
        image = read_image(source)
        _, h, _, _, _ = calibrate(image)
        corners = cv2.perspectiveTransform(outer_vertices()[None], np.linalg.inv(h))[0]
        for step in (0, 1, 3):
            points = np.roll(corners, -step, axis=0)
            _, refined, details, _, _ = calibrate(
                image,
                manual={
                    "source_points": points.tolist(),
                    "canonical_points": outer_vertices().tolist(),
                },
            )
            self.assertEqual(details["mode"], "manual_refined")
            mapped = cv2.perspectiveTransform(points[None], refined)[0]
            np.testing.assert_allclose(mapped, outer_vertices(), atol=0.01)


class ReviewRegressionTests(unittest.TestCase):
    def setUp(self):
        terrains = [
            name for name, count in TERRAIN_COUNTS.items() for _ in range(count)
        ]
        numbers = [
            number for number, count in NUMBER_COUNTS.items() for _ in range(count)
        ] + [None]
        self.tiles = [
            {"id": tile_id, "terrain": terrain, "number": number}
            for tile_id, terrain, number in zip(IDS, terrains, numbers, strict=True)
        ]

    def test_inventory_reports_extra_missing_without_reassignment(self):
        before = copy.deepcopy(self.tiles)
        self.tiles[0]["terrain"] = "fields"
        self.tiles[0]["number"] = 12
        snapshot = copy.deepcopy(self.tiles)
        issues = confirmation_issues(self.tiles, IDS[-1], True, set(IDS))
        self.assertTrue(
            any(
                "Terrain error" in x and "fields x1" in x and "forest x1" in x
                for x in issues
            )
        )
        self.assertTrue(
            any("Token error" in x and "12 x1" in x and "2 x1" in x for x in issues)
        )
        self.assertEqual(snapshot, self.tiles)
        self.assertEqual(confirmation_issues(before, IDS[-1], True, set(IDS)), [])

    def test_robber_and_orientation_are_independent_of_inventory(self):
        issues = confirmation_issues(self.tiles, None, False, set(IDS))
        self.assertTrue(any("Robber" in x for x in issues))
        self.assertTrue(any("orientation" in x for x in issues))

    def test_robber_does_not_erase_number_or_change_terrain(self):
        before = copy.deepcopy(self.tiles)
        self.assertEqual(confirmation_issues(self.tiles, IDS[0], True, set(IDS)), [])
        self.assertEqual(before, self.tiles)

    def test_unreadable_number_and_desert_number_still_block(self):
        self.tiles[0]["number"] = None
        self.tiles[-1]["number"] = 8
        issues = confirmation_issues(self.tiles, IDS[0], True, set(IDS))
        self.assertTrue(
            any(
                "Token error: check" in x and IDS[0] in x and IDS[-1] in x
                for x in issues
            )
        )

    def test_controller_export_validation_and_explicit_whole_board_review(self):
        (ROOT / "outputs/tests").mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT / "outputs/tests") as directory:
            folder = Path(directory)
            result = folder / "board.json"
            result.write_text(
                json.dumps({"tiles": [dict(t, tile_id=t["id"]) for t in self.tiles]})
            )
            exported = folder / "confirmed.json"
            with self.assertRaisesRegex(ValueError, "remaining tile"):
                confirm_result(
                    result, exported, robber=IDS[-1], orientation_confirmed=True
                )
            self.assertFalse(exported.exists())
            wire = confirm_result(
                result,
                exported,
                robber=IDS[0],
                orientation_confirmed=True,
                all_reviewed=True,
            )
            self.assertEqual(wire["schema"], "board_config_v1")
            self.assertEqual(wire["robber_tile_id"], IDS[0])
            self.assertIsNone(wire["tiles"][-1]["number"])
            self.assertLess(exported.stat().st_size, 8192)
            before = exported.read_bytes()
            with self.assertRaisesRegex(ValueError, "orientation"):
                confirm_result(result, exported, robber=IDS[0], all_reviewed=True)
            self.assertEqual(before, exported.read_bytes())
            with self.assertRaisesRegex(ValueError, "different file"):
                confirm_result(
                    result,
                    result,
                    robber=IDS[0],
                    orientation_confirmed=True,
                    all_reviewed=True,
                )

    def test_csv_corrections_and_robber_are_exported(self):
        import csv

        import jsonschema

        (ROOT / "outputs/tests").mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT / "outputs/tests") as directory:
            folder = Path(directory)
            source = folder / "board.json"
            prediction = copy.deepcopy(self.tiles)
            prediction[0]["terrain"] = "desert"
            prediction[0]["number"] = None
            source.write_text(
                json.dumps({"tiles": [dict(t, tile_id=t["id"]) for t in prediction]})
            )
            review = folder / "review.csv"
            with review.open("w", newline="") as handle:
                fields = [
                    "tile_id",
                    "verified_terrain",
                    "verified_number",
                    "verified_robber",
                    "verified",
                ]
                writer = csv.DictWriter(handle, fieldnames=fields)
                writer.writeheader()
                for tile in self.tiles:
                    writer.writerow(
                        {
                            "tile_id": tile["id"],
                            "verified_terrain": tile["terrain"],
                            "verified_number": "null"
                            if tile["number"] is None
                            else tile["number"],
                            "verified_robber": "yes" if tile["id"] == IDS[0] else "no",
                            "verified": "yes",
                        }
                    )
            wire = confirm_result(
                source, folder / "export.json", review, orientation_confirmed=True
            )
            self.assertEqual(wire["tiles"], self.tiles)
            self.assertEqual(wire["robber_tile_id"], IDS[0])
            jsonschema.validate(
                wire, json.loads((ROOT / "config/board_config.schema.json").read_text())
            )
            self.assertEqual(
                json.loads(source.read_text())["tiles"][0]["terrain"], "desert"
            )

    def test_review_is_preserved_and_different_image_cannot_reuse_it(self):
        from catan_cv.pipeline import run_image

        first = ROOT / "testing_images/our_board/with_number/number5.jpg"
        second = ROOT / "testing_images/our_board/with_number/number1.jpeg"
        if not first.exists() or not second.exists():
            self.skipTest("Development photographs unavailable.")
        (ROOT / "outputs/tests").mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT / "outputs/tests") as directory:
            out = Path(directory)
            run_image(first, out, recognize=True)
            review = out / "review.csv"
            before = review.read_bytes()
            run_image(first, out, recognize=True)
            self.assertEqual(review.read_bytes(), before)
            board_before = (out / "board.json").read_bytes()
            with self.assertRaisesRegex(ValueError, "different image or grid"):
                run_image(second, out, recognize=True)
            self.assertEqual(review.read_bytes(), before)
            self.assertEqual((out / "board.json").read_bytes(), board_before)

    def test_profile_feature_versions_cannot_silently_mix(self):
        with self.assertRaisesRegex(ValueError, "normalized v2 features"):
            TerrainRecognizer().recognize({"circular_mean_h": 30, "s": 180, "v": 190})


if __name__ == "__main__":
    unittest.main()
