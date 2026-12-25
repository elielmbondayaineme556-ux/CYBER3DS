# CYBER3DS — Game launch pipeline

## Objective

CYBER3DS must launch a legally dumped Nintendo 3DS title through a complete, validated emulation path. Parsing a file, inspecting its metadata, or executing a small CPU test program is not equivalent to launching a game.

## Current implementation boundary (audited on 2026-12-25)

The repository contains useful building blocks:

- NCCH section readers create bounded views of ExeFS and RomFS sections. They do not decrypt those sections or create a running process.
- ExeFS inspection validates its fixed header and file ranges, and can create bounded views of files such as `.code`.
- RomFS inspection and file access provide metadata lookup and bounded file reads.
- A 3DSX segment loader exists for homebrew-oriented test loading. The raw ARM program loader explicitly is not a 3DS executable parser.
- ARM9/ARM11 instruction execution remains a partial subset. CP15 MRC/MCR and MMU/TLB are not implemented; the CP15 regression test only verifies that these instructions are rejected without corrupting CPU state.
- The GPU command processor/rasterizer and audio components are partial subsystems, not a complete PICA200/audio implementation.

Therefore, **CYBER3DS does not yet have a complete commercial-game launch path**. No Monster Hunter title is confirmed to boot or run.

## Required launch stages

1. **Container identification and validation**
   - Identify supported input containers (CCI/NCSD, NCCH/CXI, and CIA package layout).
   - Validate all offsets, sizes, partition tables, and bounds before reading.
   - Reject malformed, unsupported, or truncated inputs without changing emulator state.

2. **Content availability**
   - Support only user-provided, legitimately dumped content.
   - Treat encrypted content as unavailable until a lawful, user-supplied system environment can provide the required decryption services.
   - Do not embed, distribute, derive, or request console secrets or copyrighted game data.

3. **CXI metadata and section preparation**
   - Parse the NCCH header and extended header.
   - Verify supported flags and section ranges.
   - Make ExeFS and RomFS readable only after the content state is explicitly validated.
   - Decompression and integrity checks must be separate, testable stages.

4. **Executable process construction**
   - Read the ExeFS `.code` payload and required metadata.
   - Apply supported compression handling and executable loading rules.
   - Build a process address space, permissions, stack, entry point, and initial CPU context from validated metadata.
   - Do not route a CXI through the raw ARM test-program loader.

5. **System execution environment**
   - Implement the profile-specific ARM9/ARM11 CP15 behavior needed by the target.
   - Add address translation, access permissions, exceptions/faults, and the relevant memory map.
   - Implement the kernel/SVC and IPC/service behavior required by the chosen title.
   - Keep ARM9 and ARM11 state and scheduling behavior isolated and testable.

6. **Hardware services**
   - Expand GPU emulation toward PICA200 command/state/shader behavior.
   - Integrate audio service, mixing, and Android output with deterministic tests.
   - Add input, timing, and title lifecycle handling.

7. **Game-level validation**
   - Start with small legal homebrew test cases and subsystem conformance tests.
   - Add title-specific compatibility tests only when the prerequisites above are implemented.
   - Report boot, menu, gameplay, graphics, sound, and stability separately; never infer gameplay compatibility from a parser or unit test.

## Immediate next engineering milestone

Build a transactional **decrypted-CXI loading pipeline** that connects the existing NCCH/ExeFS readers to validated executable metadata and a process-memory layout, while explicitly refusing unsupported encrypted input. Add malformed-input and rollback tests. This is a bounded milestone; it is not a claim of commercial-game compatibility.

## Device constraint

The current target device is 32-bit ARM with 2 GB RAM. Keep allocations bounded and avoid whole-file copies where possible. Even after correctness milestones, performance and memory stability must be measured on the actual device before claiming playable speed.
