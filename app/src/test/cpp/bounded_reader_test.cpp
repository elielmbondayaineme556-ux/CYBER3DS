#include "bounded_reader.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>

using namespace cyber3ds;

int main() {
    std::array<std::uint8_t, 32U> data{};
    for (std::size_t i = 0U; i < data.size(); ++i)
        data[i] = static_cast<std::uint8_t>(i);

    MemoryByteSource source(data.data(), data.size());
    BoundedReader region(source, 8U, 16U);
    assert(region.valid());
    assert(region.sizeBytes() == 16U);

    std::array<std::uint8_t, 4U> output{};
    assert(region.read(2U, output.data(), output.size()));
    assert(output[0] == 10U && output[3] == 13U);

    assert(!region.read(15U, output.data(), output.size()));
    assert(!region.read(17U, output.data(), 1U));
    assert(!region.read(0U, nullptr, 1U));
    assert(region.read(16U, nullptr, 0U));

    BoundedReader invalid(source, 24U, 9U);
    assert(!invalid.valid());
    assert(!invalid.read(0U, output.data(), output.size()));

    BoundedReader overflow(source, std::numeric_limits<std::uint64_t>::max(), 1U);
    assert(!overflow.valid());

    MemoryByteSource empty(nullptr, 0U);
    BoundedReader emptyRegion(empty, 0U, 0U);
    assert(emptyRegion.valid());
    assert(emptyRegion.read(0U, nullptr, 0U));
    return 0;
}
