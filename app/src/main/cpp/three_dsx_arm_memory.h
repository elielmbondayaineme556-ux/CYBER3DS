#pragma once

#include "arm_memory_bus.h"
#include "three_dsx_relocation.h"

#include <cstddef>
#include <cstdint>

namespace cyber3ds {

struct ThreeDsxStack {
    std::uint8_t* data;
    std::size_t size;
    std::uint32_t base;
};

// Non-owning bridge from already-loaded 3DSX segments to the bounded ARM bus.
// The caller must load segments and apply supported relocations before use.
// This is a generic test address space, not the official 3DS MMU map.
class ThreeDsxArmMemoryView final {
public:
    ThreeDsxArmMemoryView(const ThreeDsxInfo& info,
                          const ThreeDsxSegmentBuffers& buffers,
                          const ThreeDsxSegmentBases& bases,
                          const ThreeDsxStack* stack = nullptr) noexcept
        : bus_(buffers.code, info.codeSize, nullptr, 0U, bases.code, false) {
        const std::uint64_t dataMemorySize64 =
                static_cast<std::uint64_t>(info.dataSize) + info.bssSize;
        if (dataMemorySize64 > static_cast<std::uint64_t>(SIZE_MAX)) return;
        const std::size_t dataMemorySize = static_cast<std::size_t>(dataMemorySize64);
        if (info.codeSize == 0U || buffers.code == nullptr ||
            buffers.codeCapacity < info.codeSize ||
            buffers.readOnlyCapacity < info.readOnlySize ||
            buffers.dataCapacity < dataMemorySize ||
            (info.readOnlySize != 0U && buffers.readOnly == nullptr) ||
            (dataMemorySize != 0U && buffers.data == nullptr) ||
            !validPageRanges(info, bases) ||
            !validBackingRanges(info, buffers)) return;

        // Only the code segment is executable. Read-only constants, writable
        // data, and the process stack must never be valid instruction targets.
        if (info.readOnlySize != 0U &&
            !bus_.mapBank(buffers.readOnly, info.readOnlySize,
                          bases.readOnly, false, false)) return;
        if (dataMemorySize != 0U &&
            !bus_.mapBank(buffers.data, dataMemorySize,
                          bases.data, true, false)) return;
        if (stack != nullptr) {
            if (!validStack(info, bases, *stack) ||
                !validStackBacking(info, buffers, *stack) ||
                !bus_.mapBank(stack->data, stack->size, stack->base, true, false))
                return;
        }
        valid_ = true;
    }

    bool valid() const noexcept { return valid_; }
    ArmMemoryBus& bus() noexcept { return bus_; }
    const ArmMemoryBus& bus() const noexcept { return bus_; }

private:
    static bool validStack(const ThreeDsxInfo& info,
                           const ThreeDsxSegmentBases& bases,
                           const ThreeDsxStack& stack) noexcept {
        if (!stack.data || stack.size == 0U || (stack.base & 0xFFFU) != 0U ||
            (stack.size & 0xFFFU) != 0U ||
            stack.size > static_cast<std::uint64_t>(UINT32_MAX) - stack.base)
            return false;
        const std::uint64_t end = static_cast<std::uint64_t>(stack.base) + stack.size;
        const std::uint64_t dataMemorySize =
                static_cast<std::uint64_t>(info.dataSize) + info.bssSize;
        if (dataMemorySize > UINT32_MAX) return false;
        const std::uint32_t sizes[3] = {
            info.codeSize, info.readOnlySize, static_cast<std::uint32_t>(dataMemorySize)
        };
        const std::uint32_t starts[3] = {bases.code, bases.readOnly, bases.data};
        for (std::size_t i = 0U; i < 3U; ++i) {
            if (sizes[i] == 0U) continue;
            std::uint64_t aligned = 0U;
            if (!threeDsxAlignPage(sizes[i], aligned)) return false;
            if (stack.base < static_cast<std::uint64_t>(starts[i]) + aligned &&
                starts[i] < end) return false;
        }
        return true;
    }

    static bool validStackBacking(const ThreeDsxInfo& info,
                                  const ThreeDsxSegmentBuffers& buffers,
                                  const ThreeDsxStack& stack) noexcept {
        const auto begin = reinterpret_cast<std::uintptr_t>(stack.data);
        if (stack.size > UINTPTR_MAX - begin) return false;
        const auto end = begin + stack.size;
        const std::uint8_t* pointers[3] = {buffers.code, buffers.readOnly, buffers.data};
        const std::uint64_t dataMemorySize =
                static_cast<std::uint64_t>(info.dataSize) + info.bssSize;
        if (dataMemorySize > SIZE_MAX) return false;
        const std::size_t sizes[3] = {
            info.codeSize, info.readOnlySize, static_cast<std::size_t>(dataMemorySize)
        };
        for (std::size_t i = 0; i < 3; ++i) {
            if (sizes[i] == 0U) continue;
            const auto other = reinterpret_cast<std::uintptr_t>(pointers[i]);
            if (sizes[i] > UINTPTR_MAX - other) return false;
            if (begin < other + sizes[i] && other < end) return false;
        }
        return true;
    }

    static bool validBackingRanges(const ThreeDsxInfo& info,
                                   const ThreeDsxSegmentBuffers& buffers) noexcept {
        const std::uint8_t* pointers[3] = {
            buffers.code, buffers.readOnly, buffers.data
        };
        const std::uint64_t dataMemorySize =
                static_cast<std::uint64_t>(info.dataSize) + info.bssSize;
        if (dataMemorySize > SIZE_MAX) return false;
        const std::size_t sizes[3] = {
            info.codeSize, info.readOnlySize, static_cast<std::size_t>(dataMemorySize)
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
        const std::uint64_t dataMemorySize =
                static_cast<std::uint64_t>(info.dataSize) + info.bssSize;
        if (dataMemorySize > UINT32_MAX) return false;
        const std::uint32_t sizes[3] = {
            info.codeSize, info.readOnlySize, static_cast<std::uint32_t>(dataMemorySize)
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
