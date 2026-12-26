#pragma once
#include "cxi_process_image_loader.h"
#include "cxi_segment_mapping.h"
#include <cstring>

namespace cyber3ds {

// Populate caller-owned page buffers from a staged image. No allocation.
// Validate every range before changing any buffer. The staged image and
// all destination buffers must be disjoint; padding and BSS are zeroed.
inline bool populateCxiSegmentBacking(const CxiProcessImagePlan& plan,
        const CxiLoadedProcessImage& loaded, const std::uint8_t* image,
        std::size_t imageSize,
        const std::array<CxiSegmentBacking, 3U>& backing) noexcept {
    if (!image || imageSize == 0U ||
        loaded.codeBytes > imageSize ||
        loaded.bssOffsetBytes != loaded.codeBytes ||
        loaded.bssBytes != plan.bssSizeBytes ||
        loaded.bssBytes > imageSize - loaded.codeBytes)
        return false;
    const auto start = reinterpret_cast<std::uintptr_t>(image);
    if (imageSize - 1U > UINTPTR_MAX - start) return false;
    ArmMemoryBus validation(nullptr, 0U);
    // The staged image is already decoded; validate its layout as plain code.
    CxiProcessImagePlan stagedPlan = plan;
    stagedPlan.compressedCode = false;
    if (!mapCxiSegments(stagedPlan, backing, validation)) return false;
    std::size_t offset = 0U;
    for (std::size_t i = 0; i < backing.size(); ++i) {
        const auto& segment = plan.segments[i];
        const auto& src = loaded.segments[i];
        if (src.virtualAddress != segment.virtualAddress ||
            src.byteSize != segment.byteSize ||
            src.imageOffsetBytes != offset ||
            src.byteSize > loaded.codeBytes - offset)
            return false;
        offset += src.byteSize;
        if (backing[i].size == 0U) continue;
        const auto dst = reinterpret_cast<std::uintptr_t>(backing[i].data);
        if (backing[i].size - 1U > UINTPTR_MAX - dst) return false;
        if (start <= dst ? dst - start < imageSize : start - dst < backing[i].size)
            return false;
    }
    // Destination buffers must also be mutually disjoint. Otherwise zeroing
    // or copying a later segment could silently corrupt an earlier one.
    for (std::size_t i = 0; i < backing.size(); ++i) {
        if (backing[i].size == 0U) continue;
        const auto a = reinterpret_cast<std::uintptr_t>(backing[i].data);
        for (std::size_t j = i + 1U; j < backing.size(); ++j) {
            if (backing[j].size == 0U) continue;
            const auto b = reinterpret_cast<std::uintptr_t>(backing[j].data);
            if (a <= b ? b - a < backing[i].size : a - b < backing[j].size)
                return false;
        }
    }
    if (offset != loaded.codeBytes) return false;
    const auto& data = plan.segments[2U];
    if (loaded.bssBytes != 0U &&
        (data.byteSize == 0U || data.byteSize > data.reservedBytes ||
         loaded.bssBytes > data.reservedBytes - data.byteSize ||
         static_cast<std::uint64_t>(data.virtualAddress) + data.byteSize !=
             loaded.bssVirtualAddress))
        return false;
    if (loaded.bssBytes == 0U && loaded.bssVirtualAddress != 0U) return false;

    for (std::size_t i = 0; i < backing.size(); ++i) {
        if (backing[i].size == 0U) continue;
        std::memset(backing[i].data, 0, backing[i].size);
        const auto& src = loaded.segments[i];
        std::memcpy(backing[i].data, image + src.imageOffsetBytes, src.byteSize);
    }
    return true;
}

} // namespace cyber3ds
