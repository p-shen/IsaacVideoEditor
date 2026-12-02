## Purpose

Restore accidentally recorded DJI SLO footage to normal speed through an accessible local utility, while protecting original recordings and preserving video quality for subsequent editing.

## ADDED Requirements

### Requirement: Lightweight GUI access
The editor SHALL offer **Tools → Recover DJI SLO…** with video or folder selection, an output folder, Auto/4×/8× correction, automatic audio matching, optional manual companion audio for one video, Recover, progress, Cancel, per-file results and an explicit import action. Auto and automatic audio matching SHALL be the defaults. The utility SHALL work without Python, support keyboard operation, and remain usable at the editor's minimum window size.

#### Scenario: Open and configure without footage in the project
- **WHEN** a user opens the utility from Tools in an empty project
- **THEN** the user can select one or more video files and configure recovery without importing or modifying a project

#### Scenario: Keyboard and constrained window
- **WHEN** the utility opens at 760 × 560 with enlarged text
- **THEN** its controls remain reachable by keyboard and scrolling, and Escape closes the idle dialog

### Requirement: Lossless normal-speed source copies
The utility SHALL accept H.264/HEVC MP4 recordings and divide video packet timestamps and durations by the selected factor without re-encoding video. It SHALL retain video packets, resolution, orientation and color information; recovered sources SHALL retain their resulting native frame rate while editor/export timing remains 60 fps. Unsupported, missing, malformed or unprobeable inputs SHALL fail with an actionable message.

#### Scenario: Four-times recovery
- **WHEN** a 4-second 30 fps SLO recording is recovered with 4× selected
- **THEN** its normal-speed copy has approximately 1 second duration, approximately 120 fps and the same encoded video packets

#### Scenario: Eight-times recovery
- **WHEN** an 8-second 30 fps SLO recording is recovered with 8× selected
- **THEN** its copy has approximately 1 second duration, approximately 240 fps and unchanged resolution, orientation and color information

### Requirement: Optional normal-speed companion audio
The utility SHALL allow an explicitly selected companion audio file only for single-video recovery, or a uniquely matched companion per video when automatic matching is enabled. Audio SHALL retain normal speed and be encoded as AAC. If its duration differs from the corrected video by more than 250 milliseconds, the utility SHALL fail that recovery without stretching, padding or trimming audio. Embedded audio SHALL never be silently discarded: videos with embedded audio SHALL be rejected with an explanation that this tool expects DJI SLO video and separate companion audio.

#### Scenario: Matching audio
- **WHEN** a selected companion audio file matches the corrected duration within 250 milliseconds
- **THEN** the normal-speed audio is included in the recovered copy

#### Scenario: Mismatch or ambiguous batch pairing
- **WHEN** companion audio differs by more than 250 milliseconds or is supplied for several videos
- **THEN** recovery is rejected with an explanation and no final output is created for that request

#### Scenario: Replacing the selected video
- **WHEN** the user chooses another video after selecting companion audio
- **THEN** the audio selection is cleared so a companion must be explicitly selected for the new video

### Requirement: Conservative automatic speed detection
Auto SHALL compare video duration divided by 4 and by 8 with its matched or manually selected audio duration. It SHALL use a factor only when exactly one corrected duration is within 250 milliseconds of the audio duration. Missing audio, neither matching factor, or both matching factors SHALL result in a per-file **Needs review** result and no published output for that file. Manual 4×/8× overrides SHALL remain available, including video-only recovery when audio matching is disabled or no companion is found. Successful results SHALL show the factor used.

#### Scenario: Mixed recording speeds
- **WHEN** a batch contains videos whose normal-speed audio matches 4× and 8× respectively
- **THEN** Auto selects the appropriate factor independently for each video

#### Scenario: Ambiguous short clip
- **WHEN** both 4× and 8× fit the audio within the tolerance
- **THEN** the video is flagged Needs review without choosing a factor

### Requirement: Folder discovery and exact audio pairing
The utility SHALL discover non-hidden MP4 videos recursively beneath a selected source folder in a background worker. It SHALL pair each video with a unique non-hidden audio file in the same directory whose basename matches case-insensitively and whose extension is AAC, WAV, M4A or MP3. Multiple candidates SHALL be flagged Needs review without guessing. It SHALL ignore hidden folders, symbolic links and the selected output subtree, preserve input subfolders beneath the output folder, and refuse using the source folder itself or an ancestor as the output. Empty selections and discovery cancellation SHALL have clear results. Turning automatic matching off SHALL permit manual-speed video-only folder recovery. Explicit audio selection SHALL override automatic pairing for a single selected video.

#### Scenario: Camera folders and repeated filenames
- **WHEN** source subfolders contain the same MP4 filename with their own companions
- **THEN** each file uses only its same-directory companion and is recovered beneath the corresponding output subfolder

#### Scenario: Output inside the source tree
- **WHEN** the output folder is inside the scanned source tree
- **THEN** neither existing recovered files nor newly produced files from that subtree are included as inputs

#### Scenario: Missing or ambiguous companion
- **WHEN** no unique companion can be found in Auto mode
- **THEN** that file is flagged Needs review while the remaining batch continues

#### Scenario: Output contains the source folder
- **WHEN** the selected output is the source folder or an ancestor of it
- **THEN** recovery is rejected with an explanation asking for a separate output folder

### Requirement: Original and destination safety
The utility SHALL leave input files untouched, preserve filenames in the selected output folder, refuse existing destinations including aliases of sources, and publish only validated complete output. A destination appearing during processing SHALL remain unchanged. Temporary files SHALL be cleaned on failure, cancellation and shutdown. Output validation SHALL check packet count, corrected duration and preserved video attributes before publication.

#### Scenario: Destination collision
- **WHEN** an output filename exists before or appears during recovery
- **THEN** the existing file is unchanged and that recovery reports failure

#### Scenario: Failed or invalid output
- **WHEN** processing fails or the result fails validation
- **THEN** no partial output is published and the original remains unchanged

### Requirement: Responsive sequential batch and cancellation
The utility SHALL process selected videos sequentially in background processes within existing resource budgets. A file failure SHALL not stop later files; results SHALL distinguish successes and failures. Cancellation or closing an active dialog SHALL stop the current process and remaining queue, preserve already completed copies, and clean incomplete work. Application shutdown SHALL stop any remaining recovery process.

#### Scenario: Partial batch success
- **WHEN** one selected video fails and another is valid
- **THEN** the valid video is recovered and results identify both outcomes

#### Scenario: Cancel an active batch
- **WHEN** the user selects Cancel or closes the active utility
- **THEN** current and queued work stops, incomplete temporary output is removed and completed results remain available

### Requirement: Explicit import through existing editing behavior
Successful copies SHALL remain ordinary independent source files. Import SHALL occur only on explicit user action into the current project through the existing asynchronous import and undo path. Recovery alone SHALL not dirty or change the project, and project changes during recovery SHALL not change the produced files.

#### Scenario: Import and undo
- **WHEN** the user imports recovered files and subsequently undoes the import
- **THEN** the sources are added and removed through normal editor behavior while recovered files remain on disk
