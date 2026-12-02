"""Local border color normalization shared logically with iOS CVCore v2."""

import cv2
import numpy as np

from .hex_grid import tile_mask

METHOD = "local_border_normalized_hsv_texture_v2"
SCALES = np.array([5.0, 140.0, 100.0, 10.0, 25.0])


def extract_appearance(image, tile, token_mask, occlusion_mask, valid_mask):
    # Use the pale hex border as a local illumination reference, not the token.
    ring = cv2.subtract(tile_mask(tile, 0.98), tile_mask(tile, 0.82))
    ring = cv2.bitwise_and(ring, valid_mask)
    border = image[ring > 0]
    gains = 220.0 / np.maximum(
        40.0, np.quantile(border, 0.75, axis=0) if len(border) else np.zeros(3)
    )
    cx, cy = np.rint(tile["center"]).astype(int)
    roi = np.s_[cy - 91 : cy + 92, cx - 91 : cx + 92]
    normalized = np.clip(np.rint(image[roi] * gains), 0, 255).astype(np.uint8)
    hsv = cv2.cvtColor(normalized, cv2.COLOR_BGR2HSV)
    mask = cv2.bitwise_and(tile_mask(tile, 0.74), valid_mask)
    mask[(token_mask > 0) | (occlusion_mask > 0)] = 0
    cv2.circle(mask, (cx, cy), 46, 0, -1)
    local_mask = mask[roi]
    local_mask[(hsv[:, :, 2] < 25) | ((hsv[:, :, 2] > 250) & (hsv[:, :, 1] < 15))] = 0
    pixels = hsv[local_mask > 0].astype(float)
    if len(pixels) < 500:
        return None, mask
    hue, saturation, value = pixels.T
    z = np.sum(saturation * np.exp(1j * hue * 2 * np.pi / 180)) / max(
        saturation.sum(), 1e-9
    )
    circular_hue = float(np.angle(z) * 180 / (2 * np.pi) % 180)
    med = np.median(pixels, axis=0)
    appearance = [
        circular_hue,
        float(med[1]),
        float(med[2]),
        float(value.std()),
        float(np.quantile(value, 0.9) - np.quantile(value, 0.1)),
    ]
    histogram = cv2.calcHist([hsv], [0, 1], local_mask, [18, 8], [0, 180, 0, 256])
    histogram /= histogram.sum()
    return {
        "feature_method": METHOD,
        "appearance": appearance,
        "border_bgr_gains": gains.tolist(),
        "h": float(med[0]),
        "s": float(med[1]),
        "v": float(med[2]),
        "circular_mean_h": circular_hue,
        "hue_concentration": float(abs(z)),
        "mean_s": float(saturation.mean()),
        "mean_v": float(value.mean()),
        "std_v": appearance[3],
        "value_spread_90_10": appearance[4],
        "valid_pixel_count": len(pixels),
        "hsv_histogram_hs": histogram.ravel().tolist(),
        "histogram_shape": [18, 8],
        "low_saturation_fraction": float(np.mean(saturation < 90)),
        "green_hue_fraction": float(np.mean((hue > 32) & (hue < 90))),
    }, mask
