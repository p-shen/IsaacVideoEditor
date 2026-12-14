# IsaacVideoEditor Landing Page Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox syntax for tracking.

**Goal:** Help visitors understand IsaacVideoEditor and download a working package.

**Architecture:** One static page at the repository root reuses existing assets. A GitHub Pages workflow stages only the page and its required assets.

**Tech Stack:** HTML, CSS, GitHub Actions; no JavaScript or added dependencies.

**Spec:** `docs/superpowers/specs/2026-12-13-landing-page-design.md`

## Global Constraints

- Use existing project assets and verified capabilities.
- Preserve all editor code and unrelated local files.
- Publish the approved landing page to GitHub Pages following the user's publication request.
- Links must work beneath `/IsaacVideoEditor/`.

## Review Focus

- Project subpath: relative asset links must resolve in a staged deployment.
- Small screens: no horizontal overflow at 375px; download buttons remain readable.
- Keyboard users: skip link, navigation, download links, and disclosures work with visible focus.
- Package compatibility: version and platform requirements accompany direct downloads.
- JavaScript disabled: all content and downloads remain functional.

### Task 1: Page and publishing preparation

**Files:** Create `index.html`, `website.css`, `.github/workflows/pages.yml`; modify `README.md` with local preview and release-maintenance instructions.

**Interfaces:** Page uses `assets/isaac-logo.png`, `assets/isaac-logo-96.png`, `assets/fonts/PlusJakartaSans.ttf` with its license, and `docs/screenshots/landing/family-vlog-{editor,titles,audio}.jpg`. Workflow stages the same relative paths. The user rejected the original dark theme and requested the Isaac face logo and a cute family-focused design; the unused orange SVG is removed. The user later approved synthetic footage when the requested Adventure Park project's source videos were missing; the landing screenshots now show an illustrated demo in the published 0.8 app.

- [x] Build semantic page and responsive styles with explicit 0.8 download URLs verified against GitHub Releases.
- [x] Add a Pages workflow and document local preview, one-time hosting setup, and package-link maintenance.
- [x] Check HTML IDs, internal anchors, local paths, pinned release links, and the staged artifact; expected: no missing files or broken internal links.
- [x] Preview at 375px, 768px, and desktop widths and exercise navigation/download disclosures by keyboard; expected: readable content, working navigation, visible focus, no overflow.
- [x] Review the focused diff and run `git diff --check`; expected: no formatting errors or unrelated modifications.

Static content/style/configuration are verified directly rather than with implementation-mirroring unit tests. The editor's C++ tests are outside the affected scope. Local review is complete and the user has authorized publication.

## Verification results

- Local browser on macOS: 375px, 768px, 1024px, and 1440px widths without horizontal overflow. All seven image elements loaded.
- Keyboard: skip link exposes a 3px focus outline and jumps to main content; download navigation works; Enter and Space open/close the native installation and quick-start disclosures.
- Static checks: seven unique IDs, 29 links/assets, image alt text and dimensions, local asset resolution under the project subpath, and three verified versioned download links.
- Main text/button palette contrast exceeds 4.5:1.
- Parsed publishing workflow and executed its actual staging commands: exactly nine intended files, including the font license, and no old logo.
- `git diff --check` passed. Editor C++ tests were outside scope. Publication verifies the GitHub Pages workflow and the deployed page.
