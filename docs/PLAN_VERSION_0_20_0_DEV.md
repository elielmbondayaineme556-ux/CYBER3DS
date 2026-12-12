# CYBER3DS 0.20.0-dev — plan

## Objective
Create one bounded dispatch entry point for the already-tested ARM A32 data-processing subset and immediate, pre-indexed, word LDR/STR subset.

## Scope
- Classify the A32 instruction class using bits 27–26.
- Route class 00 to the existing bounded data-processing one-step pipeline.
- Route class 01 to the existing bounded memory-transfer executor.
- Return a typed result that identifies which path was selected and its status.
- Keep unsupported instruction classes explicitly rejected.
- Add deterministic integration tests for ADD, STR, LDR, unsupported classes, and unsupported CPU targets.

## Explicit limitations
This is not a complete ARM9/ARM11 CPU, instruction fetch loop, MMU, address map, cache, DMA, exception model, Thumb engine, or Nintendo 3DS emulator. Memory transfers operate only on the caller-provided bounded test buffer. The dispatcher is native infrastructure and is not exposed as a game-running UI feature.

## Acceptance criteria
- All existing native regression tests pass with strict compiler warnings.
- New unified dispatcher tests pass.
- Android armeabi-v7a debug APK builds.
- Device smoke test confirms the app opens; it does not establish 3DS game compatibility.
- Stable `main` remains unchanged until review and explicit approval.

## Legal and project boundaries
Do not bundle copyrighted games, firmware, keys, or BIOS. Use only legally obtained files the user is entitled to use.
