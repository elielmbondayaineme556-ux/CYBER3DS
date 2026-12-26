#pragma once

#include "pica200_command_stream.h"

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

// A bounded view over caller-owned register storage. This is a generic
// staging bank, not a claim that all PICA200 registers or side effects exist.
class Pica200RegisterBank final {
public:
    Pica200RegisterBank(std::uint32_t* registers,
                        std::size_t registerCount) noexcept
        : registers_(registers), registerCount_(registerCount) {}

    bool valid() const noexcept {
        return registers_ != nullptr && registerCount_ != 0U;
    }

    std::size_t size() const noexcept { return registerCount_; }

    bool read(std::uint16_t registerId, std::uint32_t& value) const noexcept {
        if (!valid() || static_cast<std::size_t>(registerId) >= registerCount_)
            return false;
        value = registers_[registerId];
        return true;
    }

    // Validate the complete stream before changing any register. This
    // prevents malformed tails and out-of-range IDs from partially applying.
    bool applyCommandStream(const std::uint32_t* words,
                            std::size_t wordCount) noexcept {
        const auto inRange = [this](const Pica200RegisterWrite& write) noexcept {
            return valid() &&
                   static_cast<std::size_t>(write.registerId) < registerCount_ &&
                   (write.parameterMask & 0xF0U) == 0U;
        };
        if (!decodePica200CommandStream(words, wordCount, inRange))
            return false;
        return decodePica200CommandStream(
            words, wordCount,
            [this](const Pica200RegisterWrite& write) noexcept {
                return this->write(write);
            });
    }

    bool applyCommandBytes(const std::uint8_t* bytes,
                           std::size_t byteCount) noexcept {
        const auto inRange = [this](const Pica200RegisterWrite& write) noexcept {
            return valid() &&
                   static_cast<std::size_t>(write.registerId) < registerCount_ &&
                   (write.parameterMask & 0xF0U) == 0U;
        };
        if (!decodePica200CommandBytes(bytes, byteCount, inRange))
            return false;
        return decodePica200CommandBytes(
            bytes, byteCount,
            [this](const Pica200RegisterWrite& write) noexcept {
                return this->write(write);
            });
    }

    // PICA200 parameter-mask bits select byte lanes, not individual bits.
    bool write(const Pica200RegisterWrite& write) noexcept {
        if (!valid() ||
            static_cast<std::size_t>(write.registerId) >= registerCount_ ||
            (write.parameterMask & 0xF0U) != 0U)
            return false;

        std::uint32_t byteMask = 0U;
        if ((write.parameterMask & 0x01U) != 0U) byteMask |= 0x000000FFU;
        if ((write.parameterMask & 0x02U) != 0U) byteMask |= 0x0000FF00U;
        if ((write.parameterMask & 0x04U) != 0U) byteMask |= 0x00FF0000U;
        if ((write.parameterMask & 0x08U) != 0U) byteMask |= 0xFF000000U;

        const std::uint32_t oldValue = registers_[write.registerId];
        registers_[write.registerId] =
            (oldValue & ~byteMask) | (write.value & byteMask);
        return true;
    }

private:
    std::uint32_t* registers_ = nullptr;
    std::size_t registerCount_ = 0U;
};

} // namespace cyber3ds
