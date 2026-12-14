# IsaacVideoEditor landing page

The visitor's main task is to download and try the editor. The user selected a landing page with a large editor screenshot, downloads, a brief feature overview, and getting-started links.

## Approach

Use a single static HTML/CSS page in the repository, ready for GitHub Pages. This is smaller and easier to maintain than a framework, and keeps the website with the project rather than in a separate hosted site. No runtime dependencies or JavaScript are needed.

## Experience

- Cute family-focused theme: pale lavender, mint, pink, rounded type and shapes, and the existing Plus Jakarta Sans font. The user primarily edits children's vlogs.
- Use the existing Isaac face PNG in the header, hero, download section, footer, and favicon. Remove the unused orange play-button SVG logo.
- Header with Features, Download, and GitHub links; hero with a clear headline, download action, and real editor screenshot.
- Concise editing overview covering clips, text/captions, audio, and MP4 export, with copy about family memories and children's adventures.
- Download section with versioned, verified 0.8 packages for Apple silicon macOS, Windows x64, and Linux x64; display requirements and link to installation instructions.
- Responsive layout, keyboard navigation, visible focus, readable contrast, and reduced-motion support.

## Constraints and scope

Use existing project assets and verified capabilities. Preserve all editor code and unrelated local files. Do not claim automatic subtitles or capabilities of unreleased builds. Publication was initially deferred for local review; the user has now authorized publishing this landing page to GitHub Pages.

GitHub Pages deployment uploads only the page and its required assets. Links must work beneath `/IsaacVideoEditor/`. Package links are explicitly versioned and must be updated when publishing a new release. Verify the page at desktop/mobile widths, with keyboard operation and local asset/link checks.
