# CYBER3DS 0.22.0-dev — plan

## Objective
Add a PC-controlled, single-instruction A32 step on top of the bounded fetch/dispatch path.

## Scope
- Read the instruction address from architectural register R15 (PC).
- Fetch one aligned 32-bit word from the caller-owned bounded memory buffer.
- Reuse the existing limited unified dispatcher.
- Advance PC by exactly four only when a supported instruction executes or its condition fails.
- Keep PC unchanged on fetch failure, unsupported instruction, or sequential-address overflow.
- Add deterministic native regression tests for execution, condition skip, unsupported encoding, fetch bounds, and PC overflow.

## Explicit limitations
This is one bounded sequential A32 step, not a continuous CPU loop. Branches, exceptions, interrupts, Thumb, MMU, caches, DMA, 3DS address mapping, firmware loading, and game execution remain out of scope. PC-relative operand semantics are not implemented; supported instruction handlers continue to reject PC as an operand/base/destination where applicable.

## Acceptance
- Native tests pass with -Wall -Wextra -Werror.
- Android armeabi-v7a debug APK builds.
- Device smoke test confirms the app opens.
- No claim of Nintendo 3DS game compatibility.
