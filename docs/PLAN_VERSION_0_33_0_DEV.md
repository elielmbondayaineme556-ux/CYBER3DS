# CYBER3DS 0.33.0-dev — plan

## Objective
Add a bounded, pure Thumb-1 16-bit instruction decoder for a deliberately small subset.

## Supported encodings
- LSL (immediate), including the encoded zero shift.
- MOVS (immediate).
- CMP (immediate).
- ADDS (immediate).
- SUBS (immediate).

## Explicit exclusions
- No Thumb instruction execution or CPU stepping.
- No branches, memory accesses, stack operations, exceptions, or system registers.
- No claim of complete ARM/Thumb compatibility.
- Existing A32 behavior is left unchanged.

## Validation
Compile with C++17 and strict warnings; run targeted decoder tests and all existing regression groups; build the Android debug APK for armeabi-v7a.
