#include "three_dsx_segment_loader.h"
#include <cassert>
#include <cstdint>
#include <cstring>

int main() {
    // 32-byte header + 24-byte relocation headers + 4 code + 2 ro + 2 initialized data (plus 3 BSS).
    std::uint8_t file[64]{};
    std::memcpy(file, "3DSX", 4);
    file[4] = 32; file[6] = 8;
    file[16] = 4; file[20] = 2; file[24] = 5; file[28] = 3;
    for (unsigned i = 0; i < 8; ++i) file[56 + i] = static_cast<std::uint8_t>(i + 1);
    std::uint8_t code[4]{9,9,9,9}, ro[2]{9,9}, data[8]{9,9,9,9,9,9,9,9};
    cyber3ds::ThreeDsxSegmentBuffers b{code,4,ro,2,data,8};
    using S = cyber3ds::ThreeDsxLoadStatus;
    assert(cyber3ds::loadThreeDsxSegments(file, sizeof(file)-1, b) == S::kInvalidFile);
    assert(code[0] == 9 && ro[0] == 9 && data[0] == 9);
    b.dataCapacity = 4;
    assert(cyber3ds::loadThreeDsxSegments(file, sizeof(file), b) == S::kInsufficientCapacity);
    assert(code[0] == 9 && ro[0] == 9 && data[0] == 9);
    b.dataCapacity = 8; b.readOnly = code + 1;
    assert(cyber3ds::loadThreeDsxSegments(file, sizeof(file), b) == S::kInvalidOutputBuffer);
    assert(code[0] == 9 && code[1] == 9 && data[0] == 9);
    b.readOnly = ro;
    // Reject source/destination aliasing before modifying any segment.
    b.data = file + 56;
    assert(cyber3ds::loadThreeDsxSegments(file, sizeof(file), b) == S::kInvalidOutputBuffer);
    assert(code[0] == 9 && ro[0] == 9 && file[56] == 1);
    b.data = data;
    // A null destination for a nonempty segment must fail atomically.
    b.readOnly = nullptr;
    assert(cyber3ds::loadThreeDsxSegments(file, sizeof(file), b) == S::kInvalidOutputBuffer);
    assert(code[0] == 9 && data[0] == 9);
    b.readOnly = ro;
    assert(cyber3ds::loadThreeDsxSegments(file, sizeof(file), b) == S::kLoaded);
    assert(code[0] == 1 && code[3] == 4 && ro[0] == 5 && ro[1] == 6);
    assert(data[0] == 7 && data[1] == 8 && data[2] == 0 && data[3] == 0 && data[4] == 0);
    assert(data[5] == 9 && data[6] == 9 && data[7] == 9);
}
