#pragma once

#include "arm_tcm_region.h"

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

// Non-owning storage view for an already configured ARM946E-S TCM region.
// Enable/disable control remains the CPU/CP15 integration's responsibility.
class Arm946TcmMemory final {
public:
    Arm946TcmMemory(std::uint8_t* backing, std::size_t backingSize,
                    const Arm946TcmRegion& region) noexcept;

    bool valid() const noexcept;
    Arm946TcmKind kind() const noexcept { return region_.kind; }
    bool contains(std::uint32_t address, std::size_t width) const noexcept {
        return valid() && region_.contains(address, width);
    }
    bool read(std::uint32_t address, std::uint8_t* output,
              std::size_t width) const noexcept;
    bool write(std::uint32_t address, const std::uint8_t* input,
               std::size_t width) noexcept;

private:
    std::uint8_t* backing_;
    std::size_t backingSize_;
    Arm946TcmRegion region_;
};

} // namespace cyber3ds
