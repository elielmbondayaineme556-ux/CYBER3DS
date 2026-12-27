#pragma once

#include "cxi_process_image_planner.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cyber3ds {

enum class CxiGuestAccess : std::uint8_t {
    kRead = 0,
    kWrite = 1,
    kExecute = 2
};

struct CxiAccessRegion {
    std::uint32_t base{0U};
    std::uint64_t size{0U};
    bool readable{false};
    bool writable{false};
    bool executable{false};
};

// Permission policy for a planned guest image. The bounded A32/Thumb
// instruction runners and interrupt cycle runner enforce selected accesses;
// this is not a guest MMU or a universal guard for CPU, DMA, service, or device
// memory accesses. 
class CxiProcessAccessPolicy final {
public:
    bool initialize(const CxiProcessImagePlan& plan,
                    std::uint32_t stackBase) noexcept {
        // Reinitialization is fail-closed: a rejected new plan must never
        // leave permissions from an earlier process active.
        valid_ = false;
        regions_ = {};
        std::array<CxiAccessRegion, 4U> candidate{};
        for (std::size_t i = 0U; i < plan.segments.size(); ++i) {
            const auto& s = plan.segments[i];
            if (s.reservedBytes == 0U) continue;
            if (s.virtualAddress == 0U ||
                (s.virtualAddress & 0xFFFU) != 0U ||
                s.reservedBytes > 0x100000000ULL - s.virtualAddress ||
                s.byteSize > s.reservedBytes)
                return false;
            candidate[i] = {s.virtualAddress, s.reservedBytes,
                true, i == 2U, i == 0U};
        }
        if (plan.stackSizeBytes == 0U ||
            (plan.stackSizeBytes & 0x0FU) != 0U ||
            (stackBase & 0xFFFU) != 0U ||
            plan.stackSizeBytes > 0x100000000ULL - stackBase)
            return false;
        candidate[3U] = {stackBase, plan.stackSizeBytes, true, true, false};

        for (std::size_t i = 0U; i < candidate.size(); ++i) {
            if (candidate[i].size == 0U) continue;
            const std::uint64_t end =
                static_cast<std::uint64_t>(candidate[i].base) + candidate[i].size;
            for (std::size_t j = i + 1U; j < candidate.size(); ++j) {
                if (candidate[j].size == 0U) continue;
                const std::uint64_t otherEnd =
                    static_cast<std::uint64_t>(candidate[j].base) + candidate[j].size;
                if (candidate[i].base < otherEnd && candidate[j].base < end)
                    return false;
            }
        }
        regions_ = candidate;
        valid_ = true;
        return true;
    }

    bool allows(std::uint32_t address, std::size_t width,
                CxiGuestAccess access) const noexcept {
        if (!valid_ || width == 0U ||
            static_cast<std::uint64_t>(address) + width > 0x100000000ULL)
            return false;
        const std::uint64_t end = static_cast<std::uint64_t>(address) + width;
        for (const auto& region : regions_) {
            if (region.size == 0U || address < region.base) continue;
            const std::uint64_t regionEnd =
                static_cast<std::uint64_t>(region.base) + region.size;
            if (end > regionEnd) continue;
            switch (access) {
                case CxiGuestAccess::kRead: return region.readable;
                case CxiGuestAccess::kWrite: return region.writable;
                case CxiGuestAccess::kExecute: return region.executable;
            }
            return false;
        }
        return false;
    }

    bool valid() const noexcept { return valid_; }

private:
    std::array<CxiAccessRegion, 4U> regions_{};
    bool valid_{false};
};

} // namespace cyber3ds
