#include "cxi_segment_mapping.h"
#include <cassert>
#include <array>
using namespace cyber3ds;
int main() {
    std::array<std::uint8_t, 4096> text{}, ro{}, data{};
    text[0] = 0x42;
    CxiProcessImagePlan p{};
    p.segments[0] = {0x1000, 1, 4, 4096};
    p.segments[1] = {0x3000, 1, 4, 4096};
    p.segments[2] = {0x5000, 1, 4, 4096};
    std::array<CxiSegmentBacking, 3> b{{{text.data(), text.size()},
        {ro.data(), ro.size()}, {data.data(), data.size()}}};
    ArmMemoryBus bus(nullptr, 0);
    assert(mapCxiSegments(p, b, bus));
    std::uint8_t value = 0;
    assert(bus.read8(0x1000, value) && value == 0x42);
    assert(!bus.write8(0x1000, 1));
    assert(!bus.write8(0x3000, 1));
    assert(bus.write8(0x5000, 7) && data[0] == 7);
    assert(!bus.read8(0x2000, value));
    auto bad = p;
    bad.segments[2].virtualAddress = 0x1000;
    assert(!mapCxiSegments(bad, b, bus));
    assert(bus.read8(0x1000, value) && value == 0x42);
    assert(bus.read8(0x5000, value) && value == 7);
    auto alias = b;
    alias[2] = alias[0];
    assert(!mapCxiSegments(p, alias, bus));
    auto shortBuffer = b;
    shortBuffer[1].size = 4;
    assert(!mapCxiSegments(p, shortBuffer, bus));
    assert(bus.read8(0x5000, value) && value == 7);
    // A failed replacement must preserve every previously mapped region.
    auto misaligned = p;
    misaligned.segments[1].virtualAddress = 0x3001U;
    assert(!mapCxiSegments(misaligned, b, bus));
    auto overflow = p;
    overflow.segments[2].virtualAddress = 0xFFFFF000U;
    overflow.segments[2].pageCount = 2U;
    overflow.segments[2].reservedBytes = 8192U;
    auto oversized = b;
    oversized[2].size = 8192U; // rejected by guest-range validation before use
    assert(!mapCxiSegments(overflow, oversized, bus));
    assert(bus.read8(0x1000U, value) && value == 0x42U);
    assert(bus.read8(0x5000U, value) && value == 7U);
    assert(!bus.write8(0x1000U, 0U));
    assert(!bus.write8(0x3000U, 0U));
    assert(!bus.read8(0xFFFFF000U, value));
    // Empty segments must have no backing, and a data-only image remains writable.
    auto sparse = p;
    sparse.segments[0] = {};
    sparse.segments[1] = {};
    auto sparseBacking = b;
    sparseBacking[0] = {};
    sparseBacking[1] = {};
    assert(mapCxiSegments(sparse, sparseBacking, bus));
    assert(!bus.read8(0x1000U, value));
    assert(bus.write8(0x5000U, 0x33U));
    assert(bus.read8(0x5000U, value) && value == 0x33U);
    assert(!mapCxiSegments(sparse, b, bus));
    assert(bus.read8(0x5000U, value) && value == 0x33U);
    auto empty = sparse;
    empty.segments[2] = {};
    std::array<CxiSegmentBacking, 3> noBacking{};
    assert(!mapCxiSegments(empty, noBacking, bus));
    assert(bus.read8(0x5000U, value) && value == 0x33U);
    auto compressed = p;
    compressed.compressedCode = true;
    // Compression applies to the source file; staged backing is already decoded.
    ArmMemoryBus compressedBus(nullptr, 0U);
    assert(mapCxiSegments(compressed, b, compressedBus));
    assert(compressedBus.read8(0x1000U, value) && value == 0x42U);
    assert(!compressedBus.write8(0x1000U, 0U));
    assert(bus.read8(0x5000U, value) && value == 0x33U);
    // A valid final page may end exactly at the 32-bit address boundary.
    auto top = p;
    top.segments[2].virtualAddress = 0xFFFFF000U;
    assert(mapCxiSegments(top, b, bus));
    assert(bus.write8(0xFFFFFFFFU, 0x5AU));
    assert(bus.read8(0xFFFFFFFFU, value) && value == 0x5AU);
    std::uint16_t wide = 0U;
    assert(!bus.read16(0xFFFFFFFFU, wide));
    assert(!bus.read8(0x5000U, value));
    // Stack mapping must follow the planner's 16-byte size alignment.
    std::array<std::uint8_t, 4096> stack{};
    auto withStack = p;
    withStack.stackSizeBytes = 4096U;
    assert(mapCxiSegmentsWithStack(withStack, b, {stack.data(), stack.size()},
                                   0x8000U, bus));
    assert(bus.write8(0x8000U, 0xABU));
    // Writable stack backing must not alias read-only code or rodata.
    assert(!mapCxiSegmentsWithStack(withStack, b, b[0], 0x9000U, bus));
    assert(!mapCxiSegmentsWithStack(withStack, b, b[1], 0x9000U, bus));
    assert(!mapCxiSegmentsWithStack(withStack, b, b[2], 0x9000U, bus));
    assert(bus.read8(0x8000U, value) && value == 0xABU);
    auto invalidStack = withStack;
    invalidStack.stackSizeBytes = 8U;
    assert(!mapCxiSegmentsWithStack(invalidStack, b, {stack.data(), 8U},
                                    0x8000U, bus));
    assert(!mapCxiSegmentsWithStack(withStack, b, {stack.data(), stack.size()},
                                    0x5000U, bus));
    assert(bus.read8(0x8000U, value) && value == 0xABU);
}
