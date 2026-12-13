# CYBER3DS 0.24.0-dev plan

## Objective
Add a narrowly scoped A32 immediate branch operation (B/BL) to the existing bounded sequential execution prototype.

## Scope
- Decode immediate A32 B and BL encodings only.
- Evaluate the instruction condition against the existing CPSR N/Z/C/V state.
- Sign-extend the 24-bit displacement and calculate the target from instruction address + 8.
- For BL, store instruction address + 4 in LR.
- Reject unsupported targets, invalid conditions/encodings, out-of-range targets, and unsafe link-address overflow.
- Integrate branch results into the existing single-step and finite program runner.

## Explicit exclusions
No indirect branches, BX/BLX, Thumb mode, exception handling, MMU, peripherals, full ARM CPU, continuous execution, or playable 3DS emulation.

## Device constraint
Keep the existing armeabi-v7a build target. This change is an incremental CPU-core experiment and does not establish that 3DS games can run on the user's 32-bit, 2 GB device.
