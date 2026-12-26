#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

namespace cyber3ds {

// A decoded PICA200 command-list register write. Decoding the envelope does
// not imply that the register is implemented by the software renderer.
struct Pica200RegisterWrite {
    std::uint16_t registerId = 0U;
    std::uint8_t parameterMask = 0U;
    std::uint32_t value = 0U;
};

namespace detail {
template <typename ReadWord, typename Visitor>
bool decodePica200Words(std::size_t wordCount, ReadWord&& readWord,
                        Visitor&& visitor) noexcept {
    if ((wordCount & 1U) != 0U) return false;

    std::size_t cursor = 0U;
    while (cursor < wordCount) {
        if (wordCount - cursor < 2U) return false;

        const std::uint32_t firstValue = readWord(cursor++);
        const std::uint32_t commandHeader = readWord(cursor++);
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
                i == 0U ? firstValue : readWord(cursor + i - 1U);
            const auto registerId = static_cast<std::uint16_t>(
                baseRegister + (consecutive ? i : 0U));
            if (!visitor(Pica200RegisterWrite{registerId, mask, value}))
                return false;
        }
        cursor += extraCount;
    }
    return true;
}
} // namespace detail

// Decodes host uint32 words. The caller must provide words in host byte order.
template <typename Visitor>
bool decodePica200CommandStream(const std::uint32_t* words,
                                std::size_t wordCount,
                                Visitor&& visitor) noexcept {
    if (wordCount != 0U && words == nullptr) return false;
    return detail::decodePica200Words(
        wordCount, [words](std::size_t index) noexcept { return words[index]; },
        static_cast<Visitor&&>(visitor));
}

// Decodes the little-endian byte stream used by 3DS command buffers. This
// overload is safe for unaligned input and does not reinterpret host memory.
template <typename Visitor>
bool decodePica200CommandBytes(const std::uint8_t* bytes,
                               std::size_t byteCount,
                               Visitor&& visitor) noexcept {
    if ((byteCount != 0U && bytes == nullptr) || (byteCount & 3U) != 0U)
        return false;
    const std::size_t wordCount = byteCount / 4U;
    return detail::decodePica200Words(
        wordCount, [bytes](std::size_t index) noexcept {
            const std::size_t offset = index * 4U;
            return static_cast<std::uint32_t>(bytes[offset]) |
                   (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U) |
                   (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U) |
                   (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
        }, static_cast<Visitor&&>(visitor));
}

} // namespace cyber3ds
