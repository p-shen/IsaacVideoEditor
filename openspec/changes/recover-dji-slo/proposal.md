## Why

Accidental DJI Action 4 SLO recordings play four or eight times too slowly. Users need a lightweight utility inside the editor to restore normal-speed source copies before editing, with optional separately recorded audio.

## What Changes

- Add **Tools → Recover DJI SLO…**, a compact dialog for choosing videos, speed correction, output folder and optional companion audio.
- Recover files sequentially without re-encoding video, show progress/results, support cancellation and explicitly import successful results.
- Preserve originals and existing destinations; validate recovery before publishing a result.
- Use the application's bundled FFmpeg/ffprobe without adding Python or another runtime dependency.
- Support recursive folder recovery with exact same-directory audio pairing, per-video Auto 4×/8× detection and manual overrides; flag uncertain pairs instead of guessing.

## Capabilities

### New Capabilities
- `dji-slo-recovery`: Safe, lossless recovery of DJI slow-motion source copies through a lightweight GUI utility.

### Modified Capabilities
None.

## Impact

New standalone recovery object and QML dialog; small additions to QML registration/resources and the Tools menu; CMake test registration and user documentation. No project schema, timeline speed effects or export timebase changes.
