#pragma once

#include "arm_memory_bus.h"
#include "three_dsx_relocation.h"

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

// Non-owning bridge from already-loaded 3DSX segments to the bounded ARM bus.
// The caller must load segments and apply supported relocations before use.
// This is a generic test address space, not the official 3DS MMU map.
class ThreeDsxArmMemoryView final {
public:
    ThreeDsxArmMemoryView(const ThreeDsxInfo& info,
                          const ThreeDsxSegmentBuffers& buffers,
                          const ThreeDsxSegmentBases& bases) noexcept
        : bus_(buffers.code, info.codeSize, nullptr, 0U, bases.code, false) {
        if (info.codeSize == 0U || buffers.code == nullptr ||
            buffers.codeCapacity < info.codeSize ||
            buffers.readOnlyCapacity < info.readOnlySize ||
            buffers.dataCapacity < info.dataSize ||
            (info.readOnlySize != 0U && buffers.readOnly == nullptr) ||
            (info.dataSize != 0U && buffers.data == nullptr) ||
            !validPageRanges(info, bases) ||
            !validBackingRanges(info, buffers)) return;

        if (info.readOnlySize != 0U &&
            !bus_.mapBank(buffers.readOnly, info.readOnlySize,
                          bases.readOnly, false)) return;
        if (info.dataSize != 0U &&
            !bus_.mapBank(buffers.data, info.dataSize,
                          bases.data, true)) return;
        valid_ = true;
    }

    bool valid() const noexcept { return valid_; }
    ArmMemoryBus& bus() noexcept { return bus_; }
    const ArmMemoryBus& bus() const noexcept { return bus_; }

private:
    static bool validBackingRanges(const ThreeDsxInfo& info,
                                   const ThreeDsxSegmentBuffers& buffers) noexcept {
        const std::uint8_t* pointers[3] = {
            buffers.code, buffers.readOnly, buffers.data
        };
        const std::size_t sizes[3] = {
            info.codeSize, info.readOnlySize, info.dataSize
        };
        for (std::size_t i = 0U; i < 3U; ++i) {
            if (sizes[i] == 0U) continue;
            const std::uintptr_t begin =
                    reinterpret_cast<std::uintptr_t>(pointers[i]);
            if (begin > UINTPTR_MAX - sizes[i]) return false;
            const std::uintptr_t end = begin + sizes[i];
            for (std::size_t j = i + 1U; j < 3U; ++j) {
                if (sizes[j] == 0U) continue;
                const std::uintptr_t other =
                        reinterpret_cast<std::uintptr_t>(pointers[j]);
                if (other > UINTPTR_MAX - sizes[j]) return false;
                const std::uintptr_t otherEnd = other + sizes[j];
                if (begin < otherEnd && other < end) return false;
            }
        }
        return true;
    }

    static bool validPageRanges(const ThreeDsxInfo& info,
                                const ThreeDsxSegmentBases& bases) noexcept {
        const std::uint32_t sizes[3] = {
            info.codeSize, info.readOnlySize, info.dataSize
        };
        const std::uint32_t starts[3] = {
            bases.code, bases.readOnly, bases.data
        };
        std::uint64_t ends[3]{};
        for (std::size_t i = 0U; i < 3U; ++i) {
            if (sizes[i] == 0U) {
                ends[i] = starts[i];
                continue;
            }
            if ((starts[i] & 0xFFFU) != 0U) return false;
            std::uint64_t aligned = 0U;
            if (!threeDsxAlignPage(sizes[i], aligned)) return false;
            ends[i] = static_cast<std::uint64_t>(starts[i]) + aligned;
            if (ends[i] > (1ULL << 32U)) return false;
        }
        for (std::size_t i = 0U; i < 3U; ++i) {
            if (sizes[i] == 0U) continue;
            for (std::size_t j = i + 1U; j < 3U; ++j) {
                if (sizes[j] == 0U) continue;
                if (static_cast<std::uint64_t>(starts[i]) < ends[j] &&
                    static_cast<std::uint64_t>(starts[j]) < ends[i])
                    return false;
            }
        }
        return true;
    }

    ArmMemoryBus bus_;
    bool valid_{false};
};

} // namespace cyber3ds
