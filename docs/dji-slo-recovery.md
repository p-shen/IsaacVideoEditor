# Recover DJI SLO recordings

Use **Tools → Recover DJI SLO…** to turn accidentally recorded DJI Action 4 slow-motion footage into normal-speed source copies before editing.

1. Copy the original SLO MP4 videos and their companion audio files to your computer.
2. Choose **Choose folder…** for a folder and its subfolders, or **Choose videos…** for individual recordings.
3. Choose a separate output folder. Copies keep their filenames and source subfolders; existing files are never replaced. A nested output folder is excluded from the input scan. The output cannot be the source folder or a folder containing it.
4. Leave **Speed correction: Auto** and **Match audio by filename** selected for automatic recovery.
5. Select **Recover folder** or **Recover**. Review the per-file results, including the speed used and any **Needs review** messages, then use **Import recovered files** to add successful copies to the current project's Media library.

Recovery alone does not change your project. Import uses the normal undo path. Keep recovered copies in place after saving a project: they are ordinary source files referenced by path.

## Video and audio

Video is copied without re-encoding. Resolution, captured video packets, rotation and color information are retained. A 4-second, 30 fps SLO recording corrected by 4× becomes approximately 1 second at 120 fps. The editor's editing and export timebase stays at 60 fps.

The tool accepts H.264 and HEVC video in MP4 files. It expects DJI SLO video without embedded audio. A file with embedded audio is rejected rather than losing its sound silently; confirm that you selected original SLO footage.

DJI's [Action 4 manual, page 13](https://dl.djicdn.com/downloads/DJI_Osmo_Action_4/UM/20230906/DJI_Osmo_Action_4_User_Manual_v1.2_en.pdf#page=13) describes separate audio stored alongside SLO video. Copy any matching audio from the original memory card before erasing it.

Automatic matching looks in each video's own folder for one audio file with the same basename, ignoring letter case, and an `.AAC`, `.WAV`, `.M4A` or `.MP3` extension. For example, `DJI_0001.MP4` matches `DJI_0001.AAC`. Multiple candidates are marked **Needs review** rather than guessed. Folder discovery and audio matching skip hidden files/folders and symbolic links.

**Auto** compares video duration divided by 4 and by 8 with the companion audio duration. It chooses a speed only when exactly one result is within **250 milliseconds**. Missing audio, mismatched timing or very short clips where both factors fit are marked **Needs review**, and the rest of the batch continues. Playback frame rate alone is not used to guess the camera mode.

To override detection, select **4×** or **8×**. For video-only recovery, turn off **Match audio by filename**. When choosing one video, **Choose other audio…** lets you pair a companion manually and disables automatic matching. Choosing another input clears that manual companion.

Companion audio is encoded as AAC at normal speed. Recovery fails if its duration differs from the manually corrected video by more than **250 milliseconds**. Audio is never stretched, padded or trimmed to force a match. Matching durations do not prove synchronization: play the recovered copy and check sound against visible action before editing.

## Progress, cancellation and failures

Folder discovery and audio matching run in the background, followed by sequential video processing. A failed file does not stop the rest of the batch. **Cancel**, Escape, or closing the dialog stops discovery, current and queued work, removes incomplete temporary output, and keeps successfully completed copies. Reopen the utility to see retained results and import completed copies. Quitting the application also stops an active recovery process.

Each result is checked before being published, including packet count, corrected duration/frame rate and video attributes. A source change, existing destination, missing dependency, invalid recording or failed inspection produces a per-file error. Choose another output folder to retry rather than overwriting existing files.

## Dependencies and verification

Packaged applications use their existing bundled FFmpeg and ffprobe. Development builds use available executables beside the application or on the executable search path, with the normal Homebrew locations as a macOS fallback. No Python installation or extra package is required.

Automated synthetic-media tests cover H.264/HEVC, B frames, 4×/8× correction, video packet hashes, rotation/color retention, companion audio, destination protection and cancellation. GUI tests cover access, explicit import/undo and keyboard behavior.

Live checks on three original Action 4 recordings also passed on Apple silicon macOS: 1080p HEVC, portrait rotation, 29.97 fps SLO playback corrected by 8× to 239.76 fps, with matching AAC companions. Encoded video packet hashes, orientation and color information were retained, every recovered video decoded successfully, and decoded audio matched its companion waveform without a measured offset. Automatic folder recovery correctly paired all three files and selected 8× independently; both helper and GUI folder outputs matched the verified manual outputs byte-for-byte. One pair was also imported and played through the running GUI. Other camera modes, perceived audio/video synchronization, and Windows/Linux still require separate validation.
