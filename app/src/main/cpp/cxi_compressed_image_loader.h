#pragma once
#include "cxi_blz_code_source.h"
#include "cxi_process_image_loader.h"

namespace cyber3ds {
// Explicit staging path for compressed code. All four buffers must be
// disjoint. The destination and loaded metadata are published only on success.
inline CxiImageLoadStatus loadCompressedCxiImage(
        const CxiProcessImagePlan& plan, const BoundedReader& code,
        std::uint8_t* packed, std::size_t packedCapacity,
        std::uint8_t* decoded, std::size_t decodedCapacity,
        std::uint8_t* scratch, std::size_t scratchCapacity,
        std::uint8_t* destination, std::size_t destinationCapacity,
        CxiLoadedProcessImage& out) noexcept {
    if (!plan.compressedCode) return CxiImageLoadStatus::kInvalidInput;
    const std::uint8_t* ptrs[] = {packed, decoded, scratch, destination};
    const std::size_t sizes[] = {packedCapacity, decodedCapacity,
                                 scratchCapacity, destinationCapacity};
    for (unsigned i = 0; i < 4; ++i) {
        if (!ptrs[i] || !sizes[i]) return CxiImageLoadStatus::kInvalidInput;
        const auto a = reinterpret_cast<std::uintptr_t>(ptrs[i]);
        if (sizes[i] - 1 > UINTPTR_MAX - a) return CxiImageLoadStatus::kInvalidInput;
        for (unsigned j = 0; j < i; ++j) {
            const auto c = reinterpret_cast<std::uintptr_t>(ptrs[j]);
            if (a <= c ? c - a < sizes[i] : a - c < sizes[j])
                return CxiImageLoadStatus::kInvalidInput;
        }
    }
    std::uint64_t expected = 0;
    for (const auto& s : plan.segments) expected += s.byteSize;
    if (expected > SIZE_MAX || expected > decodedCapacity)
        return CxiImageLoadStatus::kInsufficientScratch;
    std::size_t written = 0;
    if (!prepareCxiBlzCode(code, packed, packedCapacity, decoded,
                           decodedCapacity, static_cast<std::size_t>(expected), written))
        return CxiImageLoadStatus::kInvalidInput;
    MemoryByteSource source(decoded, written);
    BoundedReader reader(source, 0, written);
    CxiProcessImagePlan uncompressed = plan;
    uncompressed.compressedCode = false;
    return loadPlannedCxiImage(uncompressed, reader, scratch, scratchCapacity,
                               destination, destinationCapacity, out);
}
} // namespace cyber3ds
