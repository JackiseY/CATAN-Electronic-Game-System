"""Reject wrong geometry and missing board content using the iOS checks."""

import cv2
import numpy as np

from .board_detection import CalibrationError
from .hex_grid import SIZE, make_grid, outer_vertices, tile_mask


def rotation_matrix(steps):
    angle = steps * np.pi / 3
    c, s = np.cos(angle), np.sin(angle)
    return np.array(
        [[c, -s, 550 - 550 * c + 550 * s], [s, c, 550 - 550 * s - 550 * c], [0, 0, 1.0]]
    )


def validate_manual_grid(warped):
    edges = cv2.Canny(cv2.cvtColor(warped, cv2.COLOR_BGR2GRAY), 45, 120)
    lines = cv2.HoughLinesP(edges, 1, np.pi / 180, 35, minLineLength=45, maxLineGap=10)
    lines = np.empty((0, 4)) if lines is None else lines.reshape(-1, 4).astype(float)
    p, q = lines[:, :2], lines[:, 2:]
    direction = q - p
    lengths = np.linalg.norm(direction, axis=1)
    supported = 0
    for tile in make_grid():
        polygon = np.rint(tile["polygon"])
        sides = 0
        for a, b in zip(polygon, np.roll(polygon, -1, axis=0), strict=True):
            d = b - a
            length = np.linalg.norm(d)
            d /= length
            low = np.minimum((p - a) @ d, (q - a) @ d)
            high = np.maximum((p - a) @ d, (q - a) @ d)
            middle = (
                a + ((np.maximum(0.0, low) + np.minimum(length, high)) / 2)[:, None] * d
            )
            delta = middle - p
            distance = np.abs(
                direction[:, 0] * delta[:, 1] - direction[:, 1] * delta[:, 0]
            ) / np.maximum(lengths, 1e-9)
            matched = (
                (
                    np.abs(direction @ d) / np.maximum(lengths, 1e-9)
                    >= np.cos(np.deg2rad(12))
                )
                & (np.minimum(length, high) - np.maximum(0.0, low) >= 0.6 * length)
                & (distance <= 16)
            )
            sides += bool(np.any(matched))
        supported += sides >= 4
    if supported < 15:
        raise CalibrationError(
            "Manual calibration does not align the land hexes. Clear the corners and select the outer blue sea-frame corners, not hex centers or edge midpoints. A small fit residual alone does not verify alignment."
        )


def validate_board_content(warped, valid, mode, frame_rotation=0):
    edges = cv2.Canny(cv2.cvtColor(warped, cv2.COLOR_BGR2GRAY), 45, 120)
    near = cv2.dilate(edges, np.ones((13, 13), np.uint8))
    land = np.zeros((SIZE, SIZE), np.uint8)
    supported = 0
    for tile in make_grid():
        polygon = np.rint(tile["polygon"]).astype(np.int32)
        cv2.fillConvexPoly(land, polygon, 255)
        samples = np.concatenate(
            [
                a + (b - a) * np.arange(2, 19, dtype=np.float32)[:, None] / 20
                for a, b in zip(polygon, np.roll(polygon, -1, axis=0), strict=True)
            ]
        )
        xy = np.rint(samples).astype(int)
        supported += np.mean(near[xy[:, 1], xy[:, 0]] > 0) >= 0.5
    if supported < 15:
        raise CalibrationError(
            "Please provide the correct board. The expected 19-hex layout could not be verified. Check the photo and calibration corners."
        )
    missing = valid == 0
    if np.count_nonzero(missing & (land > 0)) > 80:
        raise CalibrationError(
            "Please provide a complete image. Land hexes or number-token regions are cropped out."
        )
    frame = np.zeros_like(valid)
    cv2.fillConvexPoly(frame, np.rint(outer_vertices()).astype(np.int32), 255)
    clipped = np.count_nonzero(missing & (frame > 0)) > 80
    coast = cv2.bitwise_and(cv2.dilate(land, np.ones((61, 61), np.uint8)), frame)
    if np.count_nonzero(missing & (coast > 0)) > 80:
        raise CalibrationError(
            "Please provide a complete image. Coastline or harbor connections are cropped out."
        )
    harbor_centers = np.float32(
        [
            (475, 175),
            (775, 172),
            (932, 418),
            (914, 676),
            (766, 943),
            (474, 950),
            (258, 800),
            (105, 540),
            (240, 285),
        ]
    )
    orientations = (
        1 if mode in ("automatic_frame", "automatic_reference", "manual_refined") else 6
    )
    for k in range(orientations):
        centers = cv2.perspectiveTransform(
            harbor_centers[None], rotation_matrix(k + frame_rotation)
        )[0]
        for center in centers:
            region = np.zeros_like(valid)
            cv2.circle(region, tuple(np.rint(center).astype(int)), 29, 255, -1)
            if np.count_nonzero(missing & (region > 0)) > 20:
                raise CalibrationError(
                    "Please provide a complete image. A harbor label is cropped out; all nine harbor regions must remain visible."
                )
    return {
        "verified_hexes": int(supported),
        "harbor_regions_complete": True,
        "frame_clipped": bool(clipped),
        "coverage_interpretation": "Geometric visibility only; does not identify harbor type or detect objects covering a harbor.",
    }


def frame_feature_mask(reference, reference_h):
    canonical = np.zeros((SIZE, SIZE), np.uint8)
    cv2.fillConvexPoly(canonical, np.rint(outer_vertices()).astype(np.int32), 255)
    land = np.zeros_like(canonical)
    for tile in make_grid():
        land |= tile_mask(tile, 1.0)
    canonical[cv2.dilate(land, np.ones((19, 19), np.uint8)) > 0] = 0
    return cv2.warpPerspective(
        canonical,
        np.linalg.inv(reference_h),
        (reference.shape[1], reference.shape[0]),
        flags=cv2.INTER_NEAREST,
    )
