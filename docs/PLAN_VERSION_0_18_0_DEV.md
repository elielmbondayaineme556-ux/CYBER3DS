# CYBER3DS 0.18.0-dev — Plan

## Objective
Introduce a small, bounded, little-endian memory view for isolated ARM-core development and deterministic tests.

## Scope
- Non-owning byte buffer supplied by the caller.
- Checked 8-, 16-, and 32-bit reads and writes.
- Explicit little-endian byte order.
- Reject null buffers and every access that crosses the supplied buffer boundary.
- Avoid address-plus-width arithmetic so bounds checks cannot wrap.
- Keep the interface independent from the CPU step pipeline for now.

## Limits
This is a generic test memory buffer, not a Nintendo 3DS address map, MMU, cache, bus arbitration model, DMA system, or game-loading implementation. The existing one-instruction ARM A32 pipeline is not yet connected to this memory view.

## Validation
- Native tests for read/write round trips and byte order.
- Boundary, empty-buffer, null-buffer, and maximum-address rejection tests.
- Compile with C++17, -Wall -Wextra -Werror.
- Android armeabi-v7a debug APK build.
- Device smoke test: app opens; no claim of 3DS game compatibility.

## Safety and project constraints
Do not bundle copyrighted games, firmware, keys, or BIOS. Use only legally obtained system files where future support is implemented. Keep the stable main branch unchanged pending review.
