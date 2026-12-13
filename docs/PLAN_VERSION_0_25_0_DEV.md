# CYBER3DS 0.25.0-dev — plan

## Goal
Verify that the finite A32 program runner follows PC changes produced by supported immediate B/BL instructions.

## Scope
- Exercise B followed by an instruction at its branch target.
- Exercise BL and verify the link register receives the return address.
- Verify a branch-to-self remains bounded by the caller's step limit.
- Retain the existing maximum of 4,096 steps and stop-on-error behavior.

## Explicit limits
This remains a limited A32 prototype. It does not implement a complete ARM9/ARM11 CPU, Thumb, exceptions, MMU, peripherals, Nintendo 3DS memory maps, graphics, audio, or game loading. Passing these tests does not establish that commercial 3DS games can run on the target phone.
