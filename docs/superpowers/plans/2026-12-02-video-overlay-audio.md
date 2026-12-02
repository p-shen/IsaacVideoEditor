# Video Overlay Audio Implementation Plan

> **For agentic workers:** Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox syntax for tracking.

**Goal:** Add editable narration video overlays with independently mixed audio.

**Architecture:** Extend the existing overlay/controller/MLT pipeline. Keep original overlay audio separate from runtime video proxies; expose the existing transforms and a single overlay timeline row.

**Tech Stack:** C++17, Qt Quick/QML, MLT 7, FFmpeg; no new dependencies.

**Spec:** `docs/superpowers/specs/2026-12-02-video-overlay-audio-design.md` (approved December 2, 2026).

## Global Constraints

- Preserve 60 fps, source orientation, original media and saved source paths.
- Keep the existing uncommitted framing changes intact.
- Use existing undo, cancellation, background preparation and recovery paths.
- Old projects retain silent overlay audio; new video inserts explicitly enable it.
- Execute inline in the current `codex/remaining-performance` checkout, which already contains the user's work. Do not commit mixed pre-existing changes.

## Review Focus

- Video proxies without audio must still mix original source audio at its original In frame (Task 1).
- Legacy overlays must remain silent after load/save (Task 1).
- Changing overlay source/timing during a gesture must rebuild audio and cancel cleanly (Task 2).
- Coincident overlays must remain selectable and editable by keyboard (Task 3).
- Images, silent videos and missing media must have explicit audio availability (Tasks 1–3).

### Task 1: Overlay audio model and rendering

**Files:** `src/project.h`, `src/project.cpp`, `src/visual_model.cpp`, `src/mlt_engine.cpp`, `src/editor_controller.cpp`; tests in `tests/audio_transition_test.cpp`, `tests/project_test.cpp`.

**Interfaces:** Add `VisualOverlay::audio` (muted by default for compatibility) and runtime-only `audioSourcePath`. `Project::audioControls/setAudioControls` accepts lane 3 with an overlay index. Renderer reads original audio path and source In plus proxy origin.

- [x] Add failing tests for overlay JSON roundtrip, invalid controls, legacy silence and actual audio gain/mute/fades/timing/proxy/export.
- [x] Run affected tests and confirm missing behavior.
- [x] Implement serialization, validation/equality and trimmed MLT audio tracks; preserve source paths during preview proxy substitution. Include overlay audio in solo preview.
- [x] Run model and audio render checks to green.

### Task 2: Overlay editing commands

**Files:** `src/composition_controller.cpp`, `src/editor_controller.h`, `src/editor_controller.cpp`; `tests/composition_controller_test.cpp`.

**Interfaces:** Expose `currentOverlay`, `insertSourceOverlay()`, `splitVisualOverlay()`. Retain existing `setOverlayTiming`, `begin/endVisualGesture`, add/remove/select commands. Audio lane 3 uses selected overlay.

- [x] Add failing tests for new insertion defaults, absolute timing, selection/audio edits, split fades/source origin, undo/cancel and legacy attachments.
- [x] Implement narration overlay defaults in preparation and source insertion via existing background jobs; retain old attached-file behavior on load.
- [x] Implement split at playhead and gain/mute/fades for selected overlay; rebuild on timing/audio changes, clamp fades and keep selection transactions coherent.
- [x] Run composition controller tests to green.

### Task 3: Overlay timeline and inspector

**Files:** `src/quick_timeline.h/.cpp`, `qml/Main.qml`, `qml/MediaBrowser.qml`, `qml/SourceControls.qml`, `qml/CompositionInspector.qml`, `qml/AudioMixer.qml`; `tests/quick_timeline_test.cpp`, `tests/qml_shell_test.cpp`.

**Interfaces:** Timeline exposes selectedOverlay, overlayRect and overlay selection/timing/gesture signals, bound to controller. Inspector uses currentOverlay; source insertion and file actions feed Task 2.

- [x] Replace paused-interface assertion with failing checks for accessible insert/add/select/timing/audio actions and an overlay row. Add pointer move/trim/Escape test.
- [x] Add one overlay row sharing timeline scale/scroll, pointer movement and trimming with one undo/cancel transaction.
- [x] Add overlay source actions, inspector selection list, numeric Start/In/Length, split/delete/detach, transform controls and selected overlay audio. Keep keyboard focus and target-safe numeric cancellation.
- [x] Run timeline/QML and inspector regression tests to green, including narrow layout.

### Task 4: Verification and delivery

**Files:** `README.md`, `docs/advanced-editing.md`, this plan and the approved design.

- [x] Build all targets and run full CTest suite; investigate failures against pre-existing changes.
- [x] Exercise the running macOS app with synthetic media, keyboard edits, Escape and preview placement; inspect MP4 image/audio output through the regression fixtures.
- [x] Update usage and compatibility documentation, review the final diff independently and address important findings.
- [x] Record exact verification and remaining platform/performance limits. Leave changes reviewable in the current checkout.


## Verification record

- Full Release build completed on Apple silicon macOS 15.7.3, Qt 6.12 and installed MLT/FFmpeg.
- Full CTest run passed 39/39 targets in 281.52 seconds. After the final paint-order comparator correction, affected timeline checks and the integrated overlay click/cancel/overlap keyboard checks were rerun successfully; the entire QML shell target was rerun as well.
- Real synthetic-media checks cover PCM/AAC audio, source trim and proxy origins, independent gain/mute/fades, overlap mixing, silent video, and exported MP4 picture-in-picture pixels before/during/after the overlay.
- Manual native-app checks used only temporary synthetic footage: file import, portrait picture-in-picture, Escape restoring numeric timing, and Selected overlay audio at -6 dB. The test edit was discarded on exit.
- Light/dark and large-text screenshots were generated and inspected using the software-rendered test interface. An automated Cocoa run from the command environment had no screens and could not run; native interaction was checked through the app separately.
- Independent review's selection and Solo findings were reproduced, fixed and rechecked without further findings. Documentation links and whitespace checks passed.
- Linux/Windows execution, real-camera 4K performance, VoiceOver and physical-output listening were not checked. Projects saved with visual overlays use version 10 and require this editor version.
- All implementation remains uncommitted in the current checkout with pre-existing framing edits preserved.
