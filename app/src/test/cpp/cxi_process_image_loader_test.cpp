#include "cxi_process_image_loader.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

class TestSource final : public ByteSource {
public:
    explicit TestSource(bool fail = false) : fail_(fail) {}
    std::uint64_t sizeBytes() const noexcept override { return 4U; }
    bool readAt(std::uint64_t offset, std::uint8_t* destination,
                std::size_t length) const noexcept override {
        if (fail_ || offset > 4U || length > 4U - offset) return false;
        constexpr std::array<std::uint8_t, 4U> data{{0x11U, 0x22U, 0x33U, 0x44U}};
        for (std::size_t i = 0U; i < length; ++i)
            destination[i] = data[static_cast<std::size_t>(offset) + i];
        return true;
    }
private:
    bool fail_;
};

int main() {
    TestSource source;
    BoundedReader code(source, 0U, 4U);
    CxiProcessImagePlan plan{};
    plan.segments[0] = CxiCodeSegment{0x00100000U, 1U, 2U, 0x1000U};
    plan.segments[2] = CxiCodeSegment{0x00102000U, 1U, 2U, 0x1000U};
    plan.bssSizeBytes = 4U;
    plan.stackSizeBytes = 0x1000U;
    plan.totalReservedBytes = 0x3000U; // BSS is inside the data page.

    std::array<std::uint8_t, 8U> scratch{};
    std::array<std::uint8_t, 8U> destination{};
    destination.fill(0xAAU);
    CxiLoadedProcessImage loaded{};
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kLoaded);
    assert(destination[0] == 0x11U && destination[1] == 0x22U);
    assert(destination[2] == 0x33U && destination[3] == 0x44U);
    for (std::size_t i = 4U; i < destination.size(); ++i)
        assert(destination[i] == 0U);
    assert(loaded.codeBytes == 4U && loaded.bssOffsetBytes == 4U);
    assert(loaded.bssBytes == 4U);
    assert(loaded.bssVirtualAddress == 0x00102002U);
    assert(loaded.segments[0].imageOffsetBytes == 0U);
    assert(loaded.segments[2].imageOffsetBytes == 2U);

    const auto preserved = loaded.codeBytes;
    --plan.totalReservedBytes;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    ++plan.totalReservedBytes;
    std::array<std::uint8_t, 8U> aliased{};
    assert(loadPlannedCxiImage(plan, code, aliased.data(), aliased.size(),
                               aliased.data(), aliased.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    plan.segments[2].reservedBytes = 4U;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    plan.segments[2].reservedBytes = 0x1000U;

    // The loader must distrust caller-built plans: reserved page counts,
    // 32-bit virtual ranges and inter-segment overlap are revalidated here.
    plan.segments[2].pageCount = 2U;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    plan.segments[2].pageCount = 1U;
    plan.segments[2].virtualAddress = 0x00100000U;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    plan.segments[2].virtualAddress = 0xFFFFF000U;
    plan.segments[2].pageCount = 2U;
    plan.segments[2].reservedBytes = 0x2000U;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    plan.segments[2].virtualAddress = 0x00102000U;
    plan.segments[2].pageCount = 1U;
    plan.segments[2].reservedBytes = 0x1000U;

    // BSS must fit inside the data segment's reserved pages, not merely
    // inside the destination buffer. Rejection must not publish partial data.
    destination.fill(0x5AU);
    const auto originalBss = plan.bssSizeBytes;
    plan.bssSizeBytes = 0x1000U;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    assert(loaded.codeBytes == preserved);
    for (const auto value : destination) assert(value == 0x5AU);
    plan.bssSizeBytes = originalBss;
    // A data segment with no bytes cannot host a nonempty BSS.
    const auto originalData = plan.segments[2];
    plan.segments[2] = {};
    plan.totalReservedBytes -= 0x1000U;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    assert(loaded.codeBytes == preserved);
    for (const auto value : destination) assert(value == 0x5AU);
    plan.segments[2] = originalData;
    plan.totalReservedBytes += 0x1000U;

    plan.compressedCode = true;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInvalidInput);
    plan.compressedCode = false;
    destination.fill(0x5AU);
    assert(loadPlannedCxiImage(plan, code, scratch.data(), 3U,
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kInsufficientScratch);
    assert(loaded.codeBytes == preserved);
    for (const auto value : destination) assert(value == 0x5AU);

    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), 7U, loaded) ==
           CxiImageLoadStatus::kInsufficientDestination);
    for (const auto value : destination) assert(value == 0x5AU);

    // BSS may end exactly at the reserved data-page boundary.
    std::array<std::uint8_t, 4098U> fullPage{};
    plan.bssSizeBytes = 0x1000U - plan.segments[2].byteSize;
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               fullPage.data(), fullPage.size(), loaded) ==
           CxiImageLoadStatus::kLoaded);
    assert(loaded.bssBytes == 4094U);
    assert(loaded.bssVirtualAddress == 0x00102002U);
    for (std::size_t i = loaded.bssOffsetBytes;
         i < loaded.bssOffsetBytes + loaded.bssBytes; ++i)
        assert(fullPage[i] == 0U);
    plan.bssSizeBytes = 4U;
    // Restore the output used by the failure-atomicity checks below.
    assert(loadPlannedCxiImage(plan, code, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kLoaded);
    destination.fill(0x5AU);

    TestSource failing(true);
    BoundedReader unreadable(failing, 0U, 4U);
    assert(loadPlannedCxiImage(plan, unreadable, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kReadFailure);
    assert(loaded.codeBytes == preserved);
    for (const auto value : destination) assert(value == 0x5AU);
    return 0;
}
