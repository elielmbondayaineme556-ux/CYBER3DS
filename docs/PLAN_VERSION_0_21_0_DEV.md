# CYBER3DS 0.21.0-dev — plan

## Objective
Add a bounded A32 instruction-fetch entry point. It reads exactly one aligned 32-bit instruction word from the existing caller-owned memory view, then passes that word to the 0.20 unified dispatcher.

## Scope
- Reuse the bounded little-endian `ArmMemoryBus`.
- Reject unaligned instruction addresses and reads outside the supplied buffer.
- Return the fetched address, instruction word, fetch status, and dispatcher result.
- Do not change the CPU program counter; the caller supplies the address explicitly.
- Keep the operation single-step and deterministic.

## Explicit exclusions
This is not a 3DS memory map, MMU, instruction loop, branch pipeline, exception model, firmware loader, or playable emulator. It does not add game compatibility. No copyrighted firmware, keys, BIOS, or games are bundled.

## Validation
- Test a fetched ADD instruction through the existing dispatcher.
- Test alignment and out-of-range failures.
- Verify fetch failures leave CPU registers and CPSR unchanged.
- Compile native tests with C++17, `-Wall -Wextra -Werror`.
- Build the Android `armeabi-v7a` debug APK in CI.
- Test installation and startup on the target phone before proceeding.
