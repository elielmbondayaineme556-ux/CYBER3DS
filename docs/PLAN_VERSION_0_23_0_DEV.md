# CYBER3DS 0.23.0-dev — Plan

## Objective

Add a bounded sequential program runner on top of the 0.22.0-dev PC-controlled
single-step executor.

## Scope

- Execute a caller-selected finite number of sequential A32 steps.
- Enforce a hard upper bound of 4,096 steps per call.
- Count both executed instructions and condition-failed instructions as completed
  sequential steps.
- Stop immediately on unsupported instructions, invalid fetches, alignment
  failures, or PC overflow.
- Return the requested count, completed count, stop status, and last step result.
- Reject zero and over-limit step budgets without changing CPU state.

## Explicit limitations

- No branch instructions or branch target semantics.
- No continuous background CPU loop or user-interface execution control.
- No ARM Thumb mode, exceptions, interrupts, MMU, caches, DMA, or 3DS memory map.
- No Nintendo firmware, keys, BIOS, or game files are included.
- This module is a native testable execution harness, not a playable Nintendo 3DS
  emulator. Device APK success does not establish game compatibility.

## Validation

- Compile with C++17 and strict warnings (-Wall -Wextra -Werror).
- Test valid and invalid step budgets.
- Test sequential arithmetic and PC advancement.
- Test conditional skips.
- Test that unsupported instructions stop execution without advancing PC.
- Build the Android armeabi-v7a debug APK.
- Keep the stable main branch unchanged pending separate review.
