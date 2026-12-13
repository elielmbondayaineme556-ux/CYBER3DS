# CYBER3DS 0.38.0-dev — Thumb register ALU

## Scope
This development version adds a deliberately limited subset of the Thumb-1 register data-processing format:
- ANDS Rd, Rs
- EORS Rd, Rs
- ADDS Rd, Rs
- SUBS Rd, Rs

The decoder rejects every other operation in this format. The executor updates N/Z for logical operations while preserving C/V, and updates arithmetic flags for ADD/SUB.

## Validation
CI compiles and runs the Thumb decoder, executor, fetch, and fetched-step regression tests, then builds a debug APK and checks the application ID and APK signature.

## Limitations
This is not a complete Thumb-1 implementation, not a full ARM CPU, and not a Nintendo 3DS emulator. It does not add Thumb memory instructions, general branch execution, exceptions, MMU behavior, a 3DS memory map, or game compatibility.

## Device feasibility
The target device is 32-bit ARM with 2 GB RAM. A successful build or unit test does not establish playable 3DS emulation on that hardware.
