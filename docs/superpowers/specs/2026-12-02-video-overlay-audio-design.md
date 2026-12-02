# Video overlays with independent audio

## Intent

Continue the [shared video-overlay conversation](https://chatgpt.com/share/6b1051e1-1314-83e8-91a9-3ea3215c1732): put a narration video over the main footage and choose how much audio to hear from each source.

## Current code

`VisualOverlay` already stores source trims, project placement, optional clip attachment, layer and transform. `composition_controller.cpp` supplies add, move, trim, select, remove and transform commands, with undo and gesture cancellation. `visual_renderer.cpp` composites stills and video in preview and export. The production interface deliberately hides overlay controls; `qml_shell_test.cpp` asserts their absence.

The mixer supports main clip audio, narration and music. `VisualOverlay` has no audio controls and `mlt_engine.cpp` does not mix its sound. The repository also contains uncommitted default-framing work; preserve that work without folding it into this feature's design.

## Approach

Extend the existing overlay model, compositor, controller and audio mixer. The earlier conversation proposed this architecture, and the user's continuation request supplies the feature direction. Building another FFmpeg composition pipeline would duplicate timing, preview, export and recovery behavior. Converting narration video to a separate audio import would leave visual and audio edits disconnected. Neither alternative fits the requested workflow.

## User-visible behavior

- Add **Insert as overlay** for a video selected in Media/Source. Use its marked In/Out range at the Project playhead. Also offer an **Add overlay…** local-file action after main footage exists. Probe new media asynchronously using existing preparation jobs.
- Show a single **Overlays** timeline row for this first version. Each block can be selected, moved, trimmed at either edge, split at the playhead and deleted. Use the existing timeline scale and scroll position. Provide numeric placement and source trim controls as keyboard alternatives. Escape cancels pointer and numeric edits; a gesture creates one undo command.
- Newly added narration overlays use absolute project time, bottom-right placement, Fit framing and a scale of 30% of the fitted source size. A 4% margin is the implementation default. Explain that the scale is relative to fitted size, rather than promising exactly 30% canvas width for every aspect ratio. Keep original aspect ratio. Reuse existing preview drag/resize, position, opacity, crop and animation controls.
- Retain all existing overlay layers and clip attachments in old projects. The single row can represent overlapping blocks; inspector selection lists every overlay so coincident blocks remain reachable. Preserve render ordering. New inserts use the highest existing layer so they appear over earlier layers; equal-layer order remains insertion order. Existing attachments keep their current semantics; a detach action changes them to absolute project time.
- Add **Selected overlay audio** to Audio alongside Selected clip audio, Narration and Music. Use the existing gain, mute and fade controls. Selection identifies the source by filename. Gain uses the current -60 to +12 dB range. New video overlays start at 0 dB; users can reduce the main clip independently. Image overlays and videos without audio disable these controls with an explanation.
- Solo preview isolates the selected audio source, including an overlay. Solo is never saved or exported. Existing clipping metering remains available; no new limiter or automatic ducking is included.

## Persistence and rendering

- Add `AudioControls` to each visual overlay and include it in validation, equality, undo/recovery and JSON. New saves advance the project version only as needed by the established compatibility rules. Older projects retain silent overlays when opened; new inserts explicitly enable their source audio. Do not make old saved projects unexpectedly audible.
- Mix each audible video overlay through the existing MLT timeline. Its audio starts at the effective overlay start, reads the same original source In frame, ends at its effective duration and applies independent gain/mute/fades. Images and audio-free video add no audio track. Overlapping overlays mix simultaneously.
- Overlay lane visibility continues to control its picture only; audio uses the explicit mute control. Preserve this distinction in labels/help. Opacity does not change audio gain.
- Preview and export use the same mixing code. Preview copies may lack audio: retain overlay audio from the original path and original source range while reusing the existing video proxy mapping. Runtime proxy paths and offsets must never enter saves or exports. Apply mute/solo to every overlay when preparing preview, and rebuild the audio graph when overlay timing or audio changes instead of treating it as a transform-only update.
- Splitting copies transform/audio state with the correct source-time origin. Fade-in belongs to the left piece, fade-out to the right piece; clear the inner fades and clamp remaining fades. Continue using original footage for final output and export snapshots.
- Preserve offline-media recovery, export destination collision checks and 60 fps timing. A missing original remains a clearly reported offline source; never silently substitute the video proxy's missing audio.

## Boundaries

No microphone recording, automatic ducking, noise removal, new track-master controls or additional rendering dependencies. Per-source audio is the user's explicit requirement; track masters were only a suggestion in the earlier reply. Leave existing multi-layer files fully readable without restoring a three-track interface in this increment.

## Observable success and verification

1. Insert a marked video range as an overlay, see it in the preview and timeline, move/trim/split/delete it, undo/redo and cancel edits by Escape and lost capture.
2. Adjust main and overlay audio independently; verify gain/mute/fades and boundary silence with synthetic videos containing distinguishable tones. Verify preview solo never changes export.
3. Save/reopen the mix and verify original paths, transforms and audio settings. Open a legacy overlay project and verify its audio remains silent.
4. Compare preview frames and exported MP4 pixels/audio at overlay boundaries, with video proxies enabled and with original media. Check multiple overlapping sources and missing audio.
5. Run affected model/controller/render/QML tests, then the full CTest suite. Check the running macOS app with keyboard operation, cancellation, narrow layout, light/dark appearance and large text. Report Linux/Windows and physical listening/performance checks separately if unavailable.

## Builder decisions

Reuse current widgets, icons, theme, validation and resource budgets. The builder may settle timeline hit-testing, placement rounding, precise object names and helper boundaries without another product decision. Add regression tests before substantive implementation and update the user documentation that currently says visual overlays are paused.

Status: approved by the user on December 2, 2026; implementation and verification tracked in the companion plan.
