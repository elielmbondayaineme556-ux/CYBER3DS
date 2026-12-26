# ARM memory exception integration plan

Status: design only; exception entry is not implemented by this document.

## Current boundary
A32 fetch reports alignment, missing backing, and execute denial separately. A fetch failure must not be mistaken for an executed instruction. ArmCpuState currently stores a single register array and CPSR; mode switching alone does not implement banked registers or SPSR.

## Before exception entry
- Define target-specific ARM9/ARM11 fault behavior and vector selection.
- Model banked registers and saved program status for exception modes.
- Define fault address and return-address conventions separately for prefetch and data aborts.
- Decide how memory transfer failures propagate to the CPU step without partial state changes.

## Regression criteria
- Successful fetch continues through the existing dispatcher.
- Failed fetch does not dispatch or modify general registers before exception entry.
- Exception entry saves the prior status and correct return address in the appropriate bank.
- Verify ARM and Thumb cases and target-specific behavior independently.
- Run native regressions and Android build before declaring the stage complete.

No complete emulator or final APK is implied by this plan.
