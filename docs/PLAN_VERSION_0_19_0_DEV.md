# CYBER3DS 0.19.0-dev — Plan
## Objective
Connect the bounded memory buffer to a narrowly scoped ARM A32 word load/store operation.
## Supported subset
- Immediate offset, pre-indexed addressing, word transfers only (LDR/STR).
- No base-register writeback.
- ARM9/ARM11 target identifiers accepted.
- Condition code checked against CPSR N/Z/C/V.
- PC as base or destination/source rejected.
- 4-byte alignment required; all accesses checked by bounded memory bus.
## Explicit exclusions
No byte/halfword transfers, register offsets, post-indexing, writeback, PC-relative behavior, unaligned semantics, MMU, permissions, caches, DMA, interrupts, Thumb, or complete ARM CPU. Not connected to an instruction fetch loop and not a Nintendo 3DS memory map.
## Validation
- Native LDR/STR round-trip tests.
- Condition-failed operations leave state unchanged.
- Overflow/underflow, unaligned and out-of-range accesses rejected.
- Unsupported target/encoding and PC access rejected.
- Existing regression suite and Android armeabi-v7a debug build.
- Device test required; CI success does not establish emulator compatibility.
## Project constraints
Keep stable main unchanged. Do not bundle copyrighted game, firmware, BIOS, or key files.
