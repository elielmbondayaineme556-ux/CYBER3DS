# CYBER3DS 0.16.0-dev — plan

## Objective
Integrate the bounded ARM A32 data-processing executor into the Android native shared library, rather than compiling it only in its standalone host regression test.

## Included
- Add arm_data_processing.cpp to the CMake source list for cyber3ds_core.
- Keep the existing narrowly scoped instruction subset and explicit unsupported-operation results.
- Preserve the existing standalone native regression test in CI.
- Build the Android armeabi-v7a shared library and debug APK with strict native warnings.

## Explicit limitations
- Integration into the shared library does not mean the Android UI invokes the executor.
- This is not a complete ARM9/ARM11 CPU and does not boot or run Nintendo 3DS games.
- Shifted register operands, PC reads/writes, branches, memory operations, exceptions, interrupts, Thumb, coprocessors, and privileged modes remain unsupported.
- No firmware, keys, BIOS, or game files are included.
- Keep main unchanged; this work remains on a development branch pending review and device validation.

## Acceptance
- Existing native regression tests pass with C++17, -Wall, -Wextra, and -Werror.
- CMake includes the executor in cyber3ds_core.
- Android debug APK builds for armeabi-v7a.
- The app installs and opens on the target phone; this does not establish game compatibility.
