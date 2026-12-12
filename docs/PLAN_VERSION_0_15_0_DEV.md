# CYBER3DS 0.15.0-dev — plan

## Objective
Connect the existing ARM A32 decoder, condition evaluator, register/CPSR state, and arithmetic helpers through a deliberately bounded data-processing step.

## Included
- A small executor for AND, EOR, SUB, ADD, ORR, MOV, and CMP.
- Immediate operands with ARM's rotate-right-by-even-amount rule.
- Unshifted register operands only.
- Condition-code checks against CPSR N/Z/C/V.
- Arithmetic and logical flag updates for the supported subset.
- Deterministic native regression tests and Android armeabi-v7a build.

## Explicit limitations
- This is not a complete ARM9/ARM11 CPU and does not run a game.
- Shifted register operands, PC reads/writes, branches, memory operations, exceptions, interrupts, Thumb, coprocessors, and privileged modes are out of scope.
- No Nintendo firmware, keys, BIOS, or game files are included.
- Keep the stable main branch unchanged; this work stays on its development branch pending review and device validation.

## Acceptance
- Native tests pass with C++17, -Wall, -Wextra, and -Werror.
- Android debug APK builds for armeabi-v7a.
- The app opens on the target phone; this does not establish 3DS game compatibility.
