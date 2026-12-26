#pragma once

#include "cxi_process_image_loader.h"

namespace cyber3ds {

enum class CxiPreparationStatus : std::uint8_t {
    kPrepared, kInspectionFailed, kPlanningFailed, kLoadingFailed
};

struct CxiPreparationResult {
    CxiProcessImagePlan plan{};
    CxiLoadedProcessImage image{};
};

// Prepare an already-readable CXI partition. This does not decrypt content,
// create a guest process, or execute a game. Caller owns all buffers and source.
// On failure, result and destination are unchanged; scratch may be modified.
inline CxiPreparationStatus prepareReadableCxiImage(
        const BoundedReader& partition,
        std::uint8_t* scratch, std::size_t scratchCapacity,
        std::uint8_t* destination, std::size_t destinationCapacity,
        CxiPreparationResult& out) noexcept {
    CxiExecutableViews executable{};
    if (inspectReadableCxiExecutable(partition, executable) !=
        CxiExecutableStatus::kValid)
        return CxiPreparationStatus::kInspectionFailed;
    CxiPreparationResult candidate{};
    if (planReadableCxiProcess(executable, candidate.plan) !=
        CxiProcessPlanStatus::kValid)
        return CxiPreparationStatus::kPlanningFailed;
    if (loadPlannedCxiImage(candidate.plan, executable.code, scratch,
                            scratchCapacity, destination, destinationCapacity,
                            candidate.image) != CxiImageLoadStatus::kLoaded)
        return CxiPreparationStatus::kLoadingFailed;
    out = candidate;
    return CxiPreparationStatus::kPrepared;
}

} // namespace cyber3ds
