# Licensing and provenance

## Driver changes

The proposed patch targets CE Toolchain commit `7643f1a71e0d669f67dda22e8a4c38041812ce8a` and modifies six files under `src/usbdrvce/` (three existing files and three new assembly includes). The toolchain root license and existing copyright and author notices are retained. The three new includes already carry `SPDX-License-Identifier: LGPL-3.0-or-later`.

Proposed license: LGPL-3.0-or-later, consistent with the toolchain's root makefile and license. Oldhimaster1 must confirm authorization to contribute the changes under that license before submission. This review is not a copyright clearance or a claim of exclusive ownership.

## Separate code

- ISOCE v0.4.2 retains the GPLv3 license of its inherited audio backend. Do not copy GPL-only implementation code into the LGPL patch without compatible licensing or rightsholder permission.
- The CEmu fixture is derived from earlier ISOCE emulator instrumentation. Its GPLv3 license files and source remain in the development package; it is excluded from the upstream patch. Keep test-only material separate when preparing commits. CEmu itself is not included in the proposed patch.
- EHCI and controller documentation and Linux FOTG210 driver research informed the design. The review does not establish that every historical source or generated passage is independently authored. Do not present the work as a formally clean-room implementation.

## Local checks (2026-12-04)

- Applied the six-file patch to the supplied original toolchain archive with `git apply --check` and `git apply`. All six resulting files matched the packaged source byte for byte.
- Compared the original root license and root makefile byte for byte; both unchanged. Verified the original usbdrvce header author notice remains and all three new assembly includes have the LGPL SPDX identifier.
- Screened added patch lines for identical contiguous six-line sequences after removing whitespace and comments, against 84 distinct earlier source files from the standalone ISOCE and recovered concurrent, shared-schedule and upstream-review archives. One match was found: a six-instruction sequence copying two bytes from stack arguments into a destination buffer in `usbdrvce-isoc.inc` and `hub-audio/src/test_fill.s`. This is a commonplace instruction pattern; no other six-line matches were detected. This limited screen cannot detect rewritten, translated, shorter or externally sourced code and does not prove independent provenance.
- Verified all 3,681 entries in the input package's SHA-256 manifest before editing documentation.
- Confirmed that the patch contains no standalone ISOCE audio sources, virtual USB fixtures, binary releases, ROMs, or third-party driver source files. These checks are limited to the available archives and the patch; they do not certify the entire development bundle for redistribution.

## Before submitting

Confirm the proposed license with the contributor, retain all upstream notices, and ask maintainers if they have any additional AI-assisted contribution or provenance requirements. The published contribution should contain the focused source patch and concise review notes, not the full development archive. Do not include inherited GPL fixtures or generated binaries in the LGPL driver commits. If a fixture is shared separately, preserve its license and source and verify its own provenance. Any unresolved third-party code provenance should be reviewed before merging.

References:
- https://github.com/CE-Programming/toolchain/blob/master/license
- https://github.com/CE-Programming/toolchain/blob/master/makefile
- https://ce-programming.github.io/toolchain/nightly/static/contributing.html
- https://www.gnu.org/licenses/license-compatibility.html
- https://www.gnu.org/licenses/gpl-faq.html

No changes were published to GitHub during this review.
