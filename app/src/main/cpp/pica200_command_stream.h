#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {

// Decodes the documented PICA200 command-list envelope. It deliberately does
// not interpret register meanings or execute GPU operations.
struct Pica200RegisterWrite {
    std::uint16_t registerId = 0U;
    std::uint8_t parameterMask = 0U;
    std::uint32_t value = 0U;
};

// A command consists of a parameter word, a header word, then the number of
// additional parameter words encoded in header bits 20..27. Bit 31 advances
// the register ID after each write. Bits 28..30 are reserved.
template <typename Visitor>
bool decodePica200CommandStream(const std::uint32_t* words,
                                std::size_t wordCount,
                                Visitor&& visitor) noexcept {
    if ((wordCount != 0U && words == nullptr) || (wordCount & 1U) != 0U)
        return false;

    std::size_t cursor = 0U;
    while (cursor < wordCount) {
        if (wordCount - cursor < 2U) return false;

        const std::uint32_t firstValue = words[cursor++];
        const std::uint32_t commandHeader = words[cursor++];
        if ((commandHeader & 0x70000000U) != 0U) return false;

        const std::uint16_t baseRegister =
            static_cast<std::uint16_t>(commandHeader & 0xFFFFU);
        const auto mask = static_cast<std::uint8_t>(
            (commandHeader >> 16U) & 0x0FU);
        const std::size_t extraCount =
            static_cast<std::size_t>((commandHeader >> 20U) & 0xFFU);
        const bool consecutive = (commandHeader & 0x80000000U) != 0U;

        if (extraCount > wordCount - cursor) return false;
        const std::size_t parameterCount = extraCount + 1U;
        if (consecutive &&
            parameterCount - 1U >
                static_cast<std::size_t>(
                    std::numeric_limits<std::uint16_t>::max() - baseRegister))
            return false;

        for (std::size_t i = 0U; i < parameterCount; ++i) {
            const std::uint32_t value =
                i == 0U ? firstValue : words[cursor + i - 1U];
            const auto registerId = static_cast<std::uint16_t>(
                baseRegister + (consecutive ? i : 0U));
            if (!visitor(Pica200RegisterWrite{registerId, mask, value}))
                return false;
        }
        cursor += extraCount;
    }
    return true;
}

} // namespace cyber3ds
