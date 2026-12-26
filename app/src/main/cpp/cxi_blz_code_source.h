#pragma once
#include "bounded_reader.h"
#include "cxi_blz_decoder.h"
#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {
// Prepare a compressed .code payload in caller-owned, separate buffers.
// On success, the decoded buffer can be wrapped in a MemoryByteSource.
// The caller owns both buffers and must keep the decoded buffer alive.
// No process is launched and no allocation is performed here.
inline bool prepareCxiBlzCode(const BoundedReader& code,
        std::uint8_t* packed, std::size_t packedCapacity,
        std::uint8_t* decoded, std::size_t decodedCapacity,
        std::size_t expectedBytes, std::size_t& written) noexcept {
    written = 0;
    const auto n = code.sizeBytes();
    if (!code.valid() || n < 8 || n > packedCapacity ||
        n > std::numeric_limits<std::size_t>::max() ||
        !packed || !decoded || expectedBytes > decodedCapacity ||
        expectedBytes < n) return false;
    const auto a = reinterpret_cast<std::uintptr_t>(packed);
    const auto d = reinterpret_cast<std::uintptr_t>(decoded);
    const auto size = static_cast<std::size_t>(n);
    if (size - 1 > UINTPTR_MAX - a ||
        (decodedCapacity && decodedCapacity - 1 > UINTPTR_MAX - d) ||
        (a <= d ? d - a < size : a - d < decodedCapacity)) return false;
    if (!code.read(0, packed, size)) return false;
    std::size_t result = 0;
    if (!decodeCxiBlz(packed, size, decoded, decodedCapacity, result) ||
        result != expectedBytes) return false;
    written = result;
    return true;
}
} // namespace cyber3ds
