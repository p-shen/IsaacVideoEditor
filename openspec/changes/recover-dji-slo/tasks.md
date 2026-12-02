## 1. Recovery helper

- [x] 1.1 Add regression tests and observe failure for 4×/8× timestamp correction, codec/packet/metadata retention and optional audio.
- [x] 1.2 Implement the asynchronous standalone recovery helper with sequential processing, bounded cancellation and diagnostic messages.
- [x] 1.3 Verify original/destination protection, invalid input, mixed batches, source changes, cancellation and output-validation failures.

## 2. Lightweight GUI

- [x] 2.1 Add a failing GUI test for Tools access, configuration, results, cancellation, explicit import and undo.
- [x] 2.2 Register the helper and dialog, add the Tools menu item and wire native pickers, progress, cancellation and asynchronous import.
- [x] 2.3 Verify keyboard operation, enlarged text/minimum window size, idle Escape and active cancellation in the running app.

## 3. Delivery verification

- [x] 3.1 Document the recovery workflow, dependency behavior, audio limitation and validation boundaries.
- [x] 3.2 Run OpenSpec strict validation, targeted media/UI tests, application build and the full CTest suite.
- [x] 3.3 Review the focused changes, resolve substantive findings and record platform/real-footage limits.

## 4. Automatic speed and folder recovery

- [x] 4.1 Add failing tests for mixed Auto speeds, ambiguous/absent audio, exact matching, recursive relative paths, output exclusion and cancel/restart.
- [x] 4.2 Extend the existing helper with background discovery, automatic pairing and conservative per-file speed selection.
- [x] 4.3 Update the compact GUI with folder selection, Auto as default and an audio matching toggle; verify keyboard and cancellation behavior.

## 5. Expanded verification

- [x] 5.1 Verify automatic folder recovery of the three local real DJI pairs, retained packets and audio, and the running GUI flow.
- [x] 5.2 Update user instructions and run focused tests, app build, OpenSpec validation and the full CTest suite.
- [x] 5.3 Obtain a focused review and resolve substantive findings.
