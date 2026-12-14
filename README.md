# IsaacVideoEditor

<img src="assets/isaac-logo-96.png" alt="Isaac's face, the IsaacVideoEditor logo" width="80" height="80">

A local video editor for short vlogs. Trim and arrange clips, mix audio, add titles and captions, and export an MP4. No account or paid license required.

Built with C++17, Qt Quick/QML, MLT, and FFmpeg.

[Website](https://p-shen.github.io/IsaacVideoEditor/) · [Downloads](https://github.com/p-shen/IsaacVideoEditor/releases) · [Build instructions](docs/building.md)

## Downloads

Published [GitHub Releases](https://github.com/p-shen/IsaacVideoEditor/releases) get downloads for Apple silicon Macs, Linux x64, and Windows x64 after their release builds pass. These packages include the runtime dependencies. See the [release guide](docs/releases.md) for platform requirements and how to publish or validate a release.

## Build and run

Follow the setup guide for **[macOS](docs/building.md#macos)**, **[Linux](docs/building.md#linux)**, or **[Windows](docs/building.md#windows)**. It includes dependencies, build commands, troubleshooting, and tests.

Requires CMake 3.21+, Qt 6.6+, MLT 7, and FFmpeg. Apple silicon macOS is verified; Intel Mac, Linux, and Windows remain unverified. These are development builds that require their installed dependencies.

## First edit

### 1. Import your footage

Use **File → Import** or drop files into **Media** to build a reusable library. Select a source, mark its range with **I** and **O**, then **Append** it to the end or **Insert at playhead**. For a quicker start, **File → Import and append…** adds videos directly to the edit.

To resume a saved edit, choose **Open Project** in the empty viewer or **File → Open…**.

![Media library and Source viewer with range controls, Append, and Insert at playhead](docs/screenshots/import-media.jpg)

### 2. Trim and arrange

Select a clip in **Clips** or the timeline. Drag its edges to trim, or enter **Start** and **Length** in the **Clip** inspector. For example, Start 5 s and Length 10 s keeps seconds 5–15.

Move the playhead inside a clip and click **Split**. Drag pieces to reorder them, or use the clip browser’s arrows. **Transitions** sets transitions between clips; splitting inside an active crossfade is disabled. Use the **Clip** menu to rotate footage, or **Transform** to reframe it.

Click the ruler to seek and press **Space** to preview.

![IsaacVideoEditor 0.8 editing an illustrated family vlog, with clip controls, titles, captions, and music on the timeline](docs/screenshots/landing/family-vlog-editor.jpg)

### 3. Add titles and captions

Click **Add text** at the playhead. Edit its words and style in **Text**, drag it in the viewer to position it, and move or resize its timeline block to set timing.

Open **Captions** to import SRT files or enter captions manually. Open **Files and all captions** to export SRT or choose **Burn captions into video**. Automatic transcription is not built in.

![Text inspector with A day at the park selected over an illustrated playground scene and its timing block on the timeline](docs/screenshots/landing/family-vlog-titles.jpg)

To add a narration video over your footage, select it in **Media**, mark its source range, and choose **Insert as overlay**, or use **Add overlay…**. Move and trim it on the **Overlays** row; use **Transform** to select, position, resize, split or delete overlays. New overlays appear at the bottom right. See [video overlays](docs/advanced-editing.md#video-overlays-and-narration-video) for timing and compatibility details.

### 4. Mix audio

In **Audio**, choose **Selected clip audio**, **Selected overlay audio**, **Narration**, or **Music**. Main footage and narration video each have their own volume, mute and fades. Empty sources offer **Add narration** or **Add music**; **File…** contains file replacement, recent downloads and Mixkit. Narration is imported from a file; microphone recording is not built in.

Volume, mute and music looping stay visible for the selected source. Open **Timing and fades** for fade lengths and narration placement, or **Preview and levels** for solo and metering. You can also drag gain lines and fade handles on the timeline. **Solo preview** affects playback only.

![Audio inspector with Music selected beside an illustrated family picnic, with volume, looping, fades, and the soundtrack waveform below](docs/screenshots/landing/family-vlog-audio.jpg)

### 5. Save and export

**File → Save** stores a `.isaac.json` project. Keep the original media in place: projects reference files rather than embedding them. If files move, use **File → Recovery and offline media…** to relink them or recover interrupted work.

Choose **File → Export…** for H.264/AAC MP4 at 60 fps. Export reads the original media and uses your canvas settings. **Auto resolution** follows the smallest original video in the edit, including its camera orientation. You can keep editing while export finishes; it uses the revision captured when you started it.

Native resolution is the default. Select **Optimize for iPhone** to fit large exports within 3840 × 2160 (or the portrait equivalent), preserving aspect ratio and 60 fps, with bounded H.264 level and bitrate for Photos compatibility. The export dialog shows the resulting dimensions before you choose a file. This option does not change your project canvas; retries keep the original export choice.

## Useful controls

| Control | Action |
| --- | --- |
| Space | Play/pause with the workspace focused |
| ← / → | Step one frame with the timeline focused |
| Page Up / Down | Step one second with the timeline focused |
| N / hold Option or Alt | Toggle snapping / temporarily bypass it |
| Fit / − / + | Fit the edit / zoom the timeline |
| Escape | Cancel the current gesture |
| Tab | Move between controls |

**Undo/Redo** is available in **Edit**. Hover or focus a control for help. High-resolution footage gets cached preview copies in the background; export uses the originals.

CPU, memory caches, preview quality, and background preparation adapt to available resources. Exports and preview preparation try hardware H.264 encoding with software fallback. See [workstation performance](docs/performance.md) for resource budgets, diagnostics, and validation limits.

## More detail

- [DJI SLO recovery](docs/dji-slo-recovery.md): restore normal-speed source copies through Tools, with optional companion audio.
- [Advanced editing](docs/advanced-editing.md): source ranges, audio, recovery, transforms, and transitions.
- [Titles](docs/text-overlays.md) and [captions/SRT](docs/captions.md): styling, timing, and clip attachments.
- [Interface](docs/icon-ui.md) and [accessibility](docs/universal-design.md): layout and keyboard behavior.
- [Implementation notes](docs/qt-quick-migration.md): architecture and verification.

## Project website

The landing page is live at [p-shen.github.io/IsaacVideoEditor](https://p-shen.github.io/IsaacVideoEditor/), with platform downloads and installation notes.

The [page source](index.html) and [styles](website.css) use the existing font and [Isaac face logo](assets/isaac-logo.png), with no framework or build dependencies. The [family-vlog screenshots and source notes](docs/screenshots/landing/README.md) document the illustrated demo captured in the published 0.8 app. The demo footage is synthetic; the editor interface is a real capture.

Preview from the repository root with `python3 -m http.server 8000 --bind 127.0.0.1`, then open <http://127.0.0.1:8000>.

GitHub Pages is configured to use GitHub Actions. The [Project website workflow](.github/workflows/pages.yml) publishes changes to the website files on `main`. It uploads only the page and its required assets. You can also run the workflow manually from `main`.

Download links and sizes on the page are pinned to release **0.8**. When releasing a new version, verify the uploaded packages first, then update the version, release-note links, download URLs, accessible labels, and file sizes in `index.html` together. Keep system requirements aligned with [the release guide](docs/releases.md).
