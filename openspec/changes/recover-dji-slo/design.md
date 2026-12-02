## Context

See [proposal.md](proposal.md) for motivation and [the capability spec](specs/dji-slo-recovery/spec.md) for behavior. The approved GUI design supersedes the initial Python-only proposal. The app bundles FFmpeg/ffprobe; Python is not shipped. Existing `SubtitleJob` and `UpdateChecker` provide asynchronous process/lifetime patterns. `editor.importMediaUrls()` supplies normal background probing and undo. Current checkout contains unrelated overlay/audio edits that must be preserved.

## Goals / Non-Goals

**Goals:** a small, independent utility with safe output, reliable cancellation, observable results and optional explicit import.

**Non-Goals:** companion-file guessing beyond exact filenames, timeline speed effects, stabilization, audio synthesis, Python deployment, project persistence changes or a general tool framework.

## Decisions

1. **Native helper object, direct FFmpeg invocation.** Add `DjiSloRecovery` as a QML-registered QObject with asynchronous QProcess probing, remuxing and validation. This follows existing utility patterns and avoids the Python runtime required by a script launcher. Run one job at a time and use the existing background thread budget for AAC encoding. External paths are passed as argument lists, never through a shell.
2. **Small separate dialog.** Add `DjiSloRecoveryDialog.qml` and one Tools menu item. Use existing UI controls, native file/folder pickers, bounded scrolling, accessible labels, plain-text filenames/results and keyboard focus. Close/Escape while running cancels the utility; reopening preserves its results. Explicit import invokes `editor.importMediaUrls()` and is disabled during loading/export/subtitle work.
3. **Lossless remux.** Probe selected video metadata, packet count and duration; accept only H.264/HEVC in an MP4-compatible container. Use `-c:v copy` and `setts` to divide PTS/DTS/duration by 4 or 8, preserve metadata, and write MP4 with faststart. Reject embedded audio instead of silently losing it. For optional companion audio, probe it first, enforce the 250 ms threshold and encode AAC at 256 kbps at its original speed. Do not use shortest, padding or tempo filters.
4. **Safe staging and publication.** Use a temporary directory inside the output folder, validate the result, then publish without replacement. Reject source aliases/output collisions and duplicate output names. Capture source size/modification time and reject changes before publication. Never delete or overwrite an existing destination. Keep completed output URLs independent from the active project.
5. **Bounded process handling.** Drain progress/errors, limit retained diagnostics, use probe deadlines and terminate/kill cancellation. A failure advances to the next input; cancellation stops the queue. Destructor kills/waits for the active direct child before staging destruction. Probing scans packets off the UI thread, trading extra local disk reads for validation.
6. **Automatic folder workflow.** Use a single Qt Core thread-pool worker for recursive discovery and same-directory, case-insensitive audio-basename indexing. Skip symlinks and the canonical output subtree, preserve relative paths, and use a generation counter for cancellation and restart. No Qt Concurrent or other runtime dependency is needed. Treat speed 0 as Auto and keep requested speed separate from each file's selected speed. After both probes, choose only the unique 4×/8× candidate inside the existing 250 ms duration tolerance. Missing/ambiguous/mismatching evidence becomes Needs review; manual overrides retain the existing validation. Use the same queue and safety checks for selected files and folders.
7. **Compact UI extension.** Put Choose videos and Choose folder beside each other, display a concise selection summary, make Auto default, and expose one Match audio by filename checkbox. A manually chosen companion turns automatic matching off; selecting a different input clears manual audio. Keep the existing progress, results and import actions, responsive scrolling and keyboard focus.

## Risks / Trade-offs

- Three original Action 4 MP4/AAC pairs are available locally under the ignored build directory → test Auto against these, plus synthetic mixed 4×/8× and ambiguous cases; do not commit private recordings.
- Container timestamps alone cannot identify camera mode → Auto requires uniquely matching companion-audio timing; retain manual overrides.
- Matching durations do not prove lip synchronization → document a playback check after recovery.
- Additional full-file reads for packet verification → asynchronous and sequential, no extra video encoding.
- Platform-specific paths/publication behavior → use Qt filesystem/process APIs; verify locally on macOS and report Windows/Linux checks separately.

## Migration Plan

No saved-project migration. Build and package normally: the new utility uses existing bundled media executables. Removing its menu/component restores the prior interface without affecting recovered source files.
