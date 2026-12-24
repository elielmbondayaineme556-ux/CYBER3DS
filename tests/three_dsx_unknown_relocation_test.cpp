#include "three_dsx_relocation.h"
#include <cassert>
#include <cstdint>
#include <cstring>

int main() {
    // Minimal 3DSX: 32-byte header, three 12-byte relocation headers,
    // four code bytes, one unknown relocation entry.
    std::uint8_t file[76]{};
    std::memcpy(file, "3DSX", 4);
    file[4] = 32;
    file[6] = 12;
    file[16] = 4;
    file[40] = 1; // third relocation kind, first segment
    std::uint8_t code[4]{0x11, 0x22, 0x33, 0x44};
    cyber3ds::ThreeDsxSegmentBuffers buffers{};
    buffers.code = code;
    buffers.codeCapacity = sizeof(code);
    const cyber3ds::ThreeDsxSegmentBases bases{0x100000U, 0U, 0U};
    assert(cyber3ds::applyThreeDsxRelocations(file, sizeof(file), buffers, bases)
           == cyber3ds::ThreeDsxRelocationStatus::kUnsupportedRelocationHeader);
    assert(code[0] == 0x11 && code[1] == 0x22 && code[2] == 0x33 && code[3] == 0x44);
    file[40] = 0;
    assert(cyber3ds::applyThreeDsxRelocations(file, sizeof(file), buffers, bases)
           == cyber3ds::ThreeDsxRelocationStatus::kApplied);
}
