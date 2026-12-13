# CYBER3DS 0.32.0-dev — bounded Thumb fetch

## Objective
Introduce a small, independently testable foundation for reading one 16-bit Thumb instruction from the existing bounded test-memory view.

## Included
- Require the CPU-state representation to indicate Thumb mode (CPSR.T = 1).
- Require a halfword-aligned instruction address.
- Read exactly one little-endian 16-bit value through ArmMemoryBus::read16.
- Return explicit status for wrong state, unaligned address, and out-of-range memory.
- Add native regression tests and include the module in the Android native library.

## Explicitly not included
- Thumb instruction decoding or execution.
- PC updates, pipeline behavior, exceptions, mode switching, MMU, or Nintendo 3DS memory mapping.
- Game loading, firmware, keys, graphics, or complete console emulation.

## Validation
GitHub Actions compiles the existing native regression tests, runs the new Thumb fetch tests, builds the debug APK, and uploads it as an artifact. Device installation and runtime behavior still require a user test.
