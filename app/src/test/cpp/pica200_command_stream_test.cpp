#include "pica200_command_stream.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <vector>

int main() {
    using cyber3ds::Pica200RegisterWrite;
    // One register write followed by a three-value consecutive register run.
    const std::array<std::uint32_t, 8U> words{{
        0xAABBCCDDU, 0x000F0042U,
        0x11111111U, 0x8042F100U,
        0x22222222U, 0x33333333U, 0x44444444U, 0x55555555U
    }};
    std::vector<Pica200RegisterWrite> writes;
    const bool decoded = cyber3ds::decodePica200CommandStream(
        words.data(), words.size(), [&](const Pica200RegisterWrite& write) {
            writes.push_back(write);
            return true;
        });
    assert(decoded);
    assert(writes.size() == 6U);
    assert(writes[0].registerId == 0x0042U &&
           writes[0].parameterMask == 0x0FU &&
           writes[0].value == 0xAABBCCDDU);
    assert(writes[1].registerId == 0xF100U &&
           writes[1].parameterMask == 0x02U &&
           writes[1].value == 0x11111111U);
    assert(writes[2].registerId == 0xF101U &&
           writes[2].value == 0x22222222U);
    assert(writes[4].registerId == 0xF103U &&
           writes[4].value == 0x44444444U);
    assert(writes[5].registerId == 0xF104U &&
           writes[5].value == 0x55555555U);

    const std::array<std::uint32_t, 4U> repeated{{
        7U, 0x00230010U, 8U, 9U
    }};
    writes.clear();
    assert(cyber3ds::decodePica200CommandStream(
        repeated.data(), repeated.size(), [&](const Pica200RegisterWrite& w) {
            writes.push_back(w); return true;
        }));
    assert(writes.size() == 3U);
    assert(writes[0].registerId == 0x0010U &&
           writes[2].registerId == 0x0010U);

    // Reject truncated payloads, odd word counts, reserved header bits,
    // register-index overflow and visitor-requested cancellation.
    const std::array<std::uint32_t, 2U> truncated{{1U, 0x00200010U}};
    assert(!cyber3ds::decodePica200CommandStream(
        truncated.data(), truncated.size(), [](const Pica200RegisterWrite&) {
            return true;
        }));
    assert(!cyber3ds::decodePica200CommandStream(
        words.data(), words.size() - 1U, [](const Pica200RegisterWrite&) {
            return true;
        }));
    const std::array<std::uint32_t, 2U> reserved{{1U, 0x10000010U}};
    assert(!cyber3ds::decodePica200CommandStream(
        reserved.data(), reserved.size(), [](const Pica200RegisterWrite&) {
            return true;
        }));
    const std::array<std::uint32_t, 4U> overflow{{
        1U, 0x801FFFFFU, 2U, 3U
    }};
    assert(!cyber3ds::decodePica200CommandStream(
        overflow.data(), overflow.size(), [](const Pica200RegisterWrite&) {
            return true;
        }));
    assert(!cyber3ds::decodePica200CommandStream(
        repeated.data(), repeated.size(), [](const Pica200RegisterWrite&) {
            return false;
        }));
    assert(cyber3ds::decodePica200CommandStream(
        nullptr, 0U, [](const Pica200RegisterWrite&) { return true; }));

    // Byte-oriented decoding must be little-endian and tolerate unaligned input.
    const std::array<std::uint8_t, 9U> unaligned{{
        0xEEU, 0xDDU, 0xCCU, 0xBBU, 0xAAU,
        0x42U, 0x00U, 0x0FU, 0x00U
    }};
    Pica200RegisterWrite byteWrite{};
    std::size_t byteWrites = 0U;
    assert(cyber3ds::decodePica200CommandBytes(
        unaligned.data() + 1U, 8U,
        [&](const Pica200RegisterWrite& w) {
            byteWrite = w; ++byteWrites; return true;
        }));
    assert(byteWrites == 1U);
    assert(byteWrite.registerId == 0x0042U);
    assert(byteWrite.parameterMask == 0x0FU);
    assert(byteWrite.value == 0xAABBCCDDU);
    assert(!cyber3ds::decodePica200CommandBytes(
        unaligned.data() + 1U, 7U,
        [](const Pica200RegisterWrite&) { return true; }));
    assert(!cyber3ds::decodePica200CommandBytes(
        nullptr, 4U, [](const Pica200RegisterWrite&) { return true; }));
    return 0;
}
