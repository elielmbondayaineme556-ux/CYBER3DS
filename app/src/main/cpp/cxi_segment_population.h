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
    if (!image || imageSize == 0U || plan.compressedCode ||
        loaded.codeBytes > imageSize ||
        loaded.bssOffsetBytes != loaded.codeBytes ||
        loaded.bssBytes != plan.bssSizeBytes ||
        loaded.bssBytes > imageSize - loaded.codeBytes)
        return false;
    const auto start = reinterpret_cast<std::uintptr_t>(image);
    if (imageSize - 1U > UINTPTR_MAX - start) return false;
    ArmMemoryBus validation(nullptr, 0U);
    if (!mapCxiSegments(plan, backing, validation)) return false;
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
