# Catan app validation and interface update

Date: November 19, 2026. Scope: board_recognition/App only.

## Board identification and cropped images

The app first attempts geometric sea-frame calibration. It can also match SIFT features restricted to the reference's sea/harbor artwork, excluding all land hexes plus a margin. This independent frame registration is available with Use project-board reference off and never copies terrain or number labels. Full-board reference matching remains opt-in for the unchanged terrain layout.

A candidate homography is checked for horizon crossings, spatial coverage, projected centers, and evidence of the expected hex boundaries (at least 15 of 19 regions with sufficient nearby edge support). Image-support masks then check the land polygons, a 30-pixel coastline band, and nine harbor-label ROIs for this project's frame edition. Each harbor ROI has a 29-pixel radius; at most 20 missing raster pixels are tolerated for fitting/rasterization error. Boundary/manual modes conservatively check all six possible harbor rotations. Artwork registration resolves the reference-relative rotation.

This is geometric visibility validation for the supported frame, not a classifier of harbor ratios/resources or an occlusion detector for harbor labels. It cannot establish that an object covers no information, and it is not a universal detector for all Catan editions. New artwork and independently labeled photos still need evaluation. Unreliable geometry does not authorize guessing invisible content.

- Wrong photo or unsupported hex layout: “Please provide the correct board.” followed by a reason.
- Missing land, coastline or harbor-label coverage: “Please provide a complete image.” followed by a reason.
- Missing outer sea trim with required regions retained: continue recognition and include a calibration warning.
- number5.jpg: now passes frame-only registration with reference toggle off; review terrain and number predictions separately. Passing geometry is not recognition accuracy.

## Tests

Seven hosted iOS regression tests cover wrong photos, a blue hex without land tiles, harbor and land crops, safe outer trim, number5 without full-board reference, retained photo/error state, 32 repeated native failures, and successful recognition after a failure. Synthetic crops derive from the canonical sample output; they test controlled coverage changes, not real-world accuracy.

The existing 54 Swift model/Gemini contract checks, persistence checks, and image normalization checks pass. Nine development photographs retain 19/19 terrain and number agreement with the unchanged Python pipeline when using identical Tinos prototypes. Original desktop source/config/test hashes remain checked. The numbered sample still has 16 accepted numbers; two candidates require review.

UI tests use an isolated temporary draft directory and an empty key in Debug builds. They navigate Mllm, both placeholder providers and Gemini settings, open manual-corner help, run Sample, review a hex and undo, and exercise large text and dark appearance. Test screenshots and logs are under .build/phase2 and are not production resources.

Final validation: all seven hosted regression tests and all five UI test cases passed. Dark appearance was additionally tested with the Simulator appearance explicitly set to dark; the home and provider screenshots were visually inspected. The installed Catan icon and display name were verified by a SpringBoard launch test. Simulator and unsigned iPhone builds succeeded. All 19 recorded desktop source/config/test hashes remain unchanged. These checks do not replace testing on a physical iPhone.

Additional newly arranged photographs: number2 and number5 passed automatic frame registration with full-board reference disabled. number3 was rejected because the estimated harbor-label region extended outside the image; number4 was rejected because clipped-frame coverage could not be verified. These are diagnostic outcomes, not independently labeled recognition-accuracy results.

## Gemini and branding

GeminiModelCatalog uses the official models endpoint, filters for generateContent, handles pagination, and puts the API key in a header. A returned catalog entry does not guarantee image/JSON compatibility or account access; the user can enter an exact model ID. No live provider request was made during automated tests. ChatGPT and Claude are placeholders.

The user's logo is packaged as a 1024-pixel app icon and a reusable in-app image. Catan is the display name. The Xcode scheme remains BoardRecognition. CatanTheme.swift and UI_DESIGN.md define the red/gold adaptive visual system.

References: [Gemini models API](https://ai.google.dev/api/models), [Apple app-icon asset catalogs](https://developer.apple.com/documentation/xcode/configuring-your-app-icon).
