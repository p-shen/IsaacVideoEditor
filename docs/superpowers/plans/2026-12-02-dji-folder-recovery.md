# Automatic DJI Folder Recovery Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Recover a folder of mixed DJI SLO recordings with automatically paired audio and conservative 4×/8× detection.

**Architecture:** Extend the existing standalone helper and its safe sequential queue. Prepare inputs and exact audio matches in a single background thread, detect each speed after probing, and preserve relative output paths. Extend the existing dialog with two selection buttons, Auto and a matching checkbox.

**Tech Stack:** C++17, Qt Core thread pool/QProcess, existing QML controls, FFmpeg/ffprobe and Qt Test.

**Spec:** `openspec/changes/recover-dji-slo/specs/dji-slo-recovery/spec.md`, including conservative Auto and folder discovery requirements.

## Global Constraints

- Auto chooses 4× or 8× only if exactly one corrected duration is within 250 milliseconds of companion audio.
- Match only a unique same-directory audio basename, case-insensitively, with AAC/WAV/M4A/MP3 extension; never infer from playback fps alone.
- Preserve originals, encoded video, orientation/color, relative subfolders, output collision protection, explicit undoable import and 60 fps editor/export timing.
- Skip symlinks and output subtrees, keep discovery and media work off the UI thread, and preserve cancellation/restart safety.
- Reuse the current feature checkout and dependencies. User approved both additions and requested necessary GUI improvements; continue inline without another design handoff. Leave unrelated edits and user footage intact.

## Review Focus

- Short recordings where both factors fit or neither fits: Needs review, no output (Task 1).
- Identical filenames in different directories and uppercase/lowercase companions: preserve paths and pairing (Task 1).
- Nested output, symlinks and same-folder output: never rescan outputs or overwrite sources (Task 1).
- Discovery cancellation/restart/destruction: no stale callbacks or extra processes (Task 1).
- Default Auto, manual audio override, long selections and minimum-size keyboard access (Task 2).

### Task 1: Discovery, pairing and automatic speed

**Files:** modify `src/dji_slo_recovery.h/.cpp`, `tests/dji_slo_recovery_test.cpp`.

**Interfaces:** preserve `start(files, output, speed, audio)` callers, adding optional `bool matchAudio=false`; add `startFolder(QUrl source, QUrl output, int speed, bool matchAudio=true)` and `chooseSourceFolder()`. Speed 0 means Auto; keep QML running/progress/status/results/recoveredUrls properties. Results identify the selected speed or Needs review.

- [x] Write failing synthetic tests: 4×/8× Auto with matched audio, missing and ambiguous evidence, case-insensitive exact pairing, duplicate relative filenames, nested output/symlink exclusion, manual video-only override and cancel/restart.
- [x] Run the recovery target and observe missing API/behavior failures.
- [x] Implement one-worker discovery with generation cancellation, prepared input records, independent per-file audio and speed, safe subfolder destinations and clear results.
- [x] Run all recovery tests; expected: old and new cases pass without replacing input/output data.

### Task 2: Compact GUI and user instructions

**Files:** modify `qml/DjiSloRecoveryDialog.qml`, `tests/dji_slo_gui_test.cpp`, `docs/dji-slo-recovery.md`.

**Interfaces:** consumes Task 1 APIs. Adds `sourceFolder` selection state, `chooseDjiFolderButton` and `matchDjiAudioCheck`; speed model is Auto, 4×, 8×. Selected videos and source folder are mutually exclusive. Manual audio explicitly disables automatic matching.

- [x] Add and run failing GUI tests for default Auto/audio matching and a nested folder recovering mixed speeds through the Recover action.
- [x] Add selection controls and summaries, audio matching/manual override states, Auto explanation, discovery progress and folder-specific Recover label using existing controls.
- [x] Run GUI keyboard, cancellation, large-text and import/undo checks. Update the guide for the folder workflow, matching rules and review outcomes.

### Task 3: Live verification and review

**Files:** update OpenSpec tasks and this plan; keep live media/reports in ignored `build/dji-live-test-2026-12-02/`.

- [x] Run production Auto folder recovery against the three copied DJI MP4/AAC pairs into a fresh output folder; verify retained packets, orientation, audio and automatic 8× results. Check the running GUI folder flow.
- [x] Build the app, run focused tests, strict OpenSpec validation, focused review and the full CTest suite; fix substantive review issues with regression tests.
- [x] Record evidence and remaining platform/perceived-sync limits, mark tasks complete and leave unrelated changes untouched.
