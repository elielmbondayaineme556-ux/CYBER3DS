#pragma once

#include "bounded_reader.h"
#include "three_ds_container_inspector.h"

#include <cstdint>

namespace cyber3ds {

enum class ExHeaderStatus : std::uint8_t {
    kValid, kInvalidReader, kMissingHeader, kInvalidDeclaredSize,
    kReadFailure
};

struct ExHeaderViews {
    std::uint64_t totalSizeBytes{0U};
    BoundedReader systemControlInfo;
    BoundedReader accessControlInfo;
};

// ExHeader is divided into two 0x200-byte structures. This creates bounded
// views only; it deliberately does not interpret permissions or decrypt data.
inline ExHeaderStatus inspectExHeader(const BoundedReader& partition,
                                      const NcchInfo& ncch,
                                      ExHeaderViews& out) noexcept {
    constexpr std::uint64_t kSystemControlSize = 0x200U;
    constexpr std::uint64_t kAccessControlSize = 0x200U;
    constexpr std::uint64_t kMinimumExHeaderSize =
        kSystemControlSize + kAccessControlSize;

    if (!partition.valid()) return ExHeaderStatus::kInvalidReader;
    if (ncch.exHeaderSizeBytes == 0U) return ExHeaderStatus::kMissingHeader;
    if (ncch.contentSizeBytes == 0U ||
        ncch.contentSizeBytes > partition.sizeBytes() ||
        ncch.exHeaderSizeBytes < kMinimumExHeaderSize ||
        !threeDsRangeFits(0x200U, ncch.exHeaderSizeBytes,
                          ncch.contentSizeBytes))
        return ExHeaderStatus::kInvalidDeclaredSize;

    BoundedReader system(*partition.source(),
                         partition.baseOffset() + 0x200U,
                         kSystemControlSize);
    BoundedReader access(*partition.source(),
                         partition.baseOffset() + 0x200U + kSystemControlSize,
                         kAccessControlSize);
    if (!system.valid() || !access.valid())
        return ExHeaderStatus::kInvalidDeclaredSize;

    // Confirm the complete fixed structures are readable without copying them.
    std::uint8_t probe = 0U;
    if (!system.read(0U, &probe, 1U) ||
        !access.read(kAccessControlSize - 1U, &probe, 1U))
        return ExHeaderStatus::kReadFailure;

    ExHeaderViews views{};
    views.totalSizeBytes = ncch.exHeaderSizeBytes;
    views.systemControlInfo = system;
    views.accessControlInfo = access;
    out = views;
    return ExHeaderStatus::kValid;
}

} // namespace cyber3ds
