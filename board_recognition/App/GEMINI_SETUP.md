# Gemini model selection and API setup

Updated December 1, 2026. All changes are inside board_recognition/App.

## Use the app

1. Open MLLM > Gemini.
2. Paste a Google AI Studio Gemini API key into Gemini API key. No code edit or rebuild is needed for screen entry.
3. Optionally tap Check key & refresh models. This sends the key to Google's model-list endpoint, with no photo. A successful check displays the returned candidate models. It confirms listing access, not generation access or available quota.
4. Choose a model. The menu initially offers Gemini 3.5 Flash-Lite, Gemini 3.6 Flash and Gemini 3.8 Flash. These documented image-input/text-output models support structured output. The first preset is the existing project default. Refreshing replaces the presets with catalog candidates; if the previous selection is absent, the picker selects a listed model and displays its exact ID. Custom model ID supports other IDs, including a pasted models/ prefix.
5. Import a photo using Photos, Files or Sample. Tap **Calibrate board**. This runs local homography only, without terrain/token classification or an API call. If needed, select six outer sea-frame corners using the guide.
6. Check the Grid preview. Use **Rotate board 60° clockwise** until r0c0–r0c2 are the agreed physical top row. Check **Upload photo** for small-number clarity, then enable **The grid aligns and the top row is correct**. Changing corners, rotation, or the photo invalidates this confirmation.
7. Tap **Send calibrated board to Gemini**. Only this action uploads the clean calibrated JPEG and uses generation quota. The grid overlay is never uploaded. Elapsed time includes transfer and waiting for a complete model response.
8. Tap a hex to edit it; tap its whole-board photo to open full-screen detail. Pinch to zoom up to 6x and drag to move. MLLM review uses the whole calibrated board, without per-hex segmentation. The returned Robber position is shown directly on the board. Check terrain, numbers, Robber and orientation, then tap Confirm board to review the whole board and open JSON export without opening every hex. Open only the hexes that need correction. Unknown values, missing Robber and invalid inventories still block confirmation.

One project API key can be used with different models that the project is allowed to call. A key is not a separate per-model subscription. A Gemini consumer-app subscription is not an API key or proof of API quota. Actual access depends on the Google project, model availability, key restrictions, region, billing and quota.

The key field is masked and kept only in the current screen/session. Closing/reopening the screen or restarting the app may require entering it again. Clear key removes the entry. Board drafts, exports, URLs and error messages do not contain the key. Local JSON and .env credentials are neither loaded nor packaged. Enter the key in the app for each session. The example JSON is documentation only. The project generator uses an explicit public-resource allowlist; rebuild older installations into a clean DerivedData directory to remove previously bundled files. Never distribute an app containing a shared developer key. This bring-your-own-key prototype is not a server-backed credential service.

## Requests and results

- Catalog: GET https://generativelanguage.googleapis.com/v1beta/models, with pagination and x-goog-api-key.
- Recognition: POST https://generativelanguage.googleapis.com/v1beta/models/{selectedModel}:generateContent.
- Body: existing board-recognition prompt, base64 JPEG inline_data, application/json response MIME type and responseJsonSchema. Sampling parameters use the model default. The cloud copy renders directly from the imported image through the homography at 2200×2200. JPEG quality starts at 0.90 and only reduces as needed (minimum 0.78); resolution falls back to 2000, 1800, then 1600 if needed to meet a 1,536,000-byte cap. Metadata is omitted. Base64 adds roughly one third. The original prepared CV input is retained unchanged. The request builder also retains a defensive 12 MiB rejection limit.
- Catalog filtering requires a Gemini model with generateContent and hides obvious specialized model families. The catalog does not provide definitive image/JSON capability flags, so the app does not claim that every returned candidate will work.
- Redirects are refused so credential headers are never forwarded to another endpoint. Response envelopes over 4 MiB are rejected before JSON decoding; URLSession still buffers the download before this check.
- Model changes affect the next explicitly sent request. Changing the key cancels model-list loading and discards stale listing results. Setup controls are disabled during recognition. Requests have bounded timeouts and cancellation; there is no automatic chargeable retry or automatic fallback to a different model.
- The returned board must contain 19 unique valid positions. The API's one-based positions are converted once to the editor's zero-based IDs. Invalid, blocked, incomplete or malformed responses leave the previous board intact. The model cannot auto-confirm or bypass manual review.
- Ports stay in raw response JSON; the current editable/exported board contract contains the land-board setup. The local geometry engine supplies homography before Gemini. Gemini supplies terrain/token predictions without measured CV similarity scores. Its prompt fixes the canonical five-row orientation and approximate normalized tile centers; the model can still make errors, so manual review is required.

## Troubleshooting

| Message | Action |
|---|---|
| Invalid or expired API key | Replace it with a Gemini API key from Google AI Studio; paste the value only. |
| HTTP 401/403 | Check project/API permission, key restrictions, billing and region. |
| HTTP 404 | Refresh the catalog and choose another available model or correct the custom ID. |
| HTTP 400 request rejected | Check image/structured-output support and project availability; a provider invalid-key reason is reported separately. |
| HTTP 429 | Check project quota/billing and wait before retrying. |
| HTTP 5xx | Retry later; the app does not retry automatically. |
| Network/timeout | Check the connection or try a faster model; the previous board remains available. |
| Invalid/incomplete board JSON | Try another model or clearer photo. No partial board is applied. |

## Verification

- See AUDIT_REPORT.md for the latest executed checks and their limits.
- Tests/GeminiNetworkTests.swift runs the actual URLSession/service path using a local URLProtocol interceptor: paginated listing, duplicate removal, filtering, exact selected-model URLs for all three presets, key headers, inline image bytes and JSON schema, successful board conversion, 400/403/404/429/503 handling, redacted errors, timeouts, pagination cycles and local placeholder rejection.
- Simulator UI checks cover the visible three-model menu, changing models, custom-ID mode, provider navigation and empty-key validation.
- The user has demonstrated a successful live response in the Simulator; the automated checks here use no real API key and make no live Google generation call. Mocked tests verify client behavior; the first real request still depends on the user's account and service availability.

Run offline network tests with `bash Scripts/check_gemini.sh`. Logs and UI result bundles are under .build/gemini.

## Official references checked

- [Model listing and pagination](https://aistudio.google.com/api-reference/models/list-models)
- [GenerateContent REST API](https://aistudio.google.com/api-reference/generate-content)
- [Gemini 3.5 Flash-Lite](https://aistudio.google.com/docs/models/gemini-3.5-flash-lite)
- [Gemini 3.6 Flash](https://aistudio.google.com/docs/models/gemini-3.6-flash)
- [Gemini 3.8 Flash](https://aistudio.google.com/docs/models/gemini-3.8-flash)
- [API keys](https://aistudio.google.com/docs/api-key)
- [Image input limits](https://aistudio.google.com/docs/image-understanding)
- [Troubleshooting](https://aistudio.google.com/docs/troubleshooting)

## Paste-validation follow-up

The previous local alphabet check was reproduced in the running Simulator before any request reached Google. Input handling now trims whitespace and common invisible formatting only at the boundary, allows printable ASCII credential formats for Google to validate, and distinguishes ellipses, quotes, internal whitespace/newlines and hidden characters without echoing key contents. SecureField dots are explicitly explained as masking, not an error. Regression cases cover boundary BOM/zero-width characters, internal formatting, CR/LF, quoted/truncated inputs and printable symbols. The original user entry remained masked, so its exact offending character was not determined.
