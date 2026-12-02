# DJI SLO Recovery Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** Provide Tools → Recover DJI SLO… as a safe, lightweight normal-speed recovery utility.

**Architecture:** A standalone QML-registered QObject runs FFmpeg/ffprobe asynchronously, stages and validates each recovered MP4, and exposes progress/results. A separate compact dialog invokes it and imports successful files through the existing editor API.

**Tech Stack:** C++17, Qt 6.6+ Quick/QML, bundled FFmpeg/ffprobe, Qt Test/CTest.

**Spec:** `openspec/changes/recover-dji-slo/specs/dji-slo-recovery/spec.md`; technical decisions in the sibling `design.md`.

## Global Constraints

- Explicit 4× or 8× correction, video stream copy, no timeline or 60 fps export changes.
- Preserve original media, existing destinations, captured packets, orientation and color information.
- Companion audio only for one video; reject duration differences greater than 250 milliseconds; AAC 256 kbps at normal speed.
- No new runtime dependencies; media work stays off the UI thread and runs sequentially.
- Preserve unrelated overlay/audio edits; work in the existing `codex/remaining-performance` checkout. User explicitly requested immediate implementation after the approved design.

## Review Focus

- Existing destination or alias, including a destination created while FFmpeg is running: never replace it (Task 1).
- Malformed media, missing tools, invalid speed and paths with Unicode/spaces: actionable failure without partial output (Task 1).
- B frames, rotation and color tags: retained packets and metadata at corrected timing (Task 1).
- Cancellation in probe/remux or application teardown: no child process or staging leak (Task 1).
- Dialog reopen, project changes and keyboard use at minimum size: preserve results and use explicit undoable import (Task 2).

### Task 1: Safe asynchronous recovery helper

**Files:** create `src/dji_slo_recovery.h/.cpp`, `tests/dji_slo_recovery_test.cpp`; modify `CMakeLists.txt`.

**Interfaces:** consumes existing performance budget and local executable discovery; produces QML type `DjiSloRecovery` with `running`, `progress`, `status`, `results` (QStringList), `recoveredUrls` (QVariantList), `start(QVariantList files, QUrl folder, int speed, QUrl audio)`, and `cancel()`; native `chooseVideos()`, `chooseFolder()`, `chooseAudio()` return URLs for the GUI. Every state change emits `changed()`.

- [x] Write Qt tests for 4× H.264/8× HEVC recovery and matching/mismatching audio; compare packet data hashes, counts, duration/rate, color and rotation.
- [x] Run the new target before implementation; expect a missing helper/type failure.
- [x] Implement asynchronous probe → optional audio probe → remux → verify → publish; continue file failures, stop cancellation, keep originals and outputs safe.
- [x] Add and run safety cases from Review Focus, including process teardown, failed executable, duplicate names and destination race. Expected: all new tests pass.
- [x] Record verification in the execution ledger. Leave changes uncommitted so unrelated user edits are not included in a commit.

### Task 2: Tools menu and compact recovery dialog

**Files:** create `qml/DjiSloRecoveryDialog.qml`, `tests/dji_slo_gui_test.cpp`; modify `src/qml_registration.cpp`, `qml/Main.qml`, `qml/qml.qrc`, `CMakeLists.txt`.

**Interfaces:** consumes Task 1 helper API and `editor.importMediaUrls(QVariantList)`; produces Tools menu item `djiSloRecoveryMenuItem` and dialog `djiSloRecoveryDialog`. Recovery itself never changes the project.

- [x] Write and run GUI test before wiring: menu trigger opens dialog, fields/buttons exist and idle Escape dismisses it. Expected: fail because menu/dialog is missing.
- [x] Add menu, registered helper and scrollable dialog using house controls; validate mandatory selections and single-video audio, show progress/results, Cancel, explicit Import and Reveal folder.
- [x] Extend tests to recover a synthetic clip, import and undo, reopen results, cancel on close and exercise keyboard at 760 × 560 with large text. Expected: targeted GUI tests pass without QML warnings.
- [x] Build the app and inspect the flow in a real window, including keyboard/cancel behavior. Record screenshots and results outside committed source.

### Task 3: Documentation, review and full verification

**Files:** create `docs/dji-slo-recovery.md`; add a focused README link; update OpenSpec task checkboxes.

**Interfaces:** consumes completed GUI workflow and its verified limits; produces user instructions and validation evidence.

- [x] Document Tools workflow, preserved source frame rate, optional audio, destination/cancellation behavior and real-footage/platform limits.
- [x] Run `openspec validate recover-dji-slo --strict`, build, targeted recovery tests and `ctest --test-dir build --output-on-failure`. Expected: validation and tests pass; distinguish any baseline failures.
- [x] Request a fresh review of only the recovery feature; fix substantive findings with regression tests and repeat affected checks.
- [x] Update OpenSpec tasks and execution ledger; report files, verification and limits without committing unrelated work.
