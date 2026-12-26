#pragma once
#include <cstdint>

namespace cyber3ds {
// A normalized, aligned ARM9 protection region. This is not a CP15
// register decoder; register masks and reset values are not assumed here.
struct Arm9ProtectionRegion {
    std::uint32_t base{0};
    std::uint64_t size{0};
    bool enabled{false};
};

// Validate the normalized range before use. A 4 GiB region is representable.
constexpr bool validArm9Region(const Arm9ProtectionRegion& r) noexcept {
    return r.size >= 4096ULL && r.size <= 0x100000000ULL &&
           (r.size & (r.size - 1ULL)) == 0ULL &&
           (static_cast<std::uint64_t>(r.base) % r.size) == 0ULL;
}

// True only when the complete access lies inside the region. A zero-width
// access or an access wrapping the 32-bit address space never matches.
constexpr bool arm9RegionContains(const Arm9ProtectionRegion& r,
                                   std::uint32_t address,
                                   std::uint32_t width) noexcept {
    if (!r.enabled || !validArm9Region(r) || width == 0U || address < r.base)
        return false;
    const std::uint64_t offset = static_cast<std::uint64_t>(address) - r.base;
    return offset < r.size && static_cast<std::uint64_t>(width) <= r.size - offset;
}
// Normalized permissions, independent of CP15 register encoding.
enum class Arm9Access { Read, Write, Execute };
struct Arm9Permissions {
    bool read{false};
    bool write{false};
    bool execute{false};
};
constexpr bool arm9RegionAllows(const Arm9ProtectionRegion& region,
                                const Arm9Permissions& permissions,
                                std::uint32_t address, std::uint32_t width,
                                Arm9Access access) noexcept {
    if (!arm9RegionContains(region, address, width)) return false;
    switch (access) {
    case Arm9Access::Read: return permissions.read;
    case Arm9Access::Write: return permissions.write;
    case Arm9Access::Execute: return permissions.execute;
    }
    return false;
}
} // namespace cyber3ds
