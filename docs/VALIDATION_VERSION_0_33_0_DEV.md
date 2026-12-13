# CYBER3DS 0.33.0-dev — validation

## Required checks
- LSL immediate decode, including shift amount zero and maximum encoded shift.
- MOVS, CMP, ADDS, and SUBS immediate field extraction.
- Explicit rejection of unsupported Thumb formats.
- Existing memory-transfer, bounded-program-runner, CPU-state, A32/Thumb-state, and bounded Thumb-fetch regressions.
- Android debug APK build for armeabi-v7a.

## Scope
A passing decoder test confirms only recognition and field extraction for the listed encodings. It does not demonstrate Thumb execution, game compatibility, or complete 3DS emulation.
