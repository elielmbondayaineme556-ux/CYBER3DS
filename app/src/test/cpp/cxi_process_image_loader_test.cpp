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

class CompressedTestSource final : public ByteSource {
public:
    std::uint64_t sizeBytes() const noexcept override { return bytes.size(); }
    bool readAt(std::uint64_t offset, std::uint8_t* destination, std::size_t length) const noexcept override {
        if (offset > bytes.size() || length > bytes.size() - offset) return false;
        for (std::size_t i = 0U; i < length; ++i) destination[i] = bytes[static_cast<std::size_t>(offset) + i];
        return true;
    }
    std::array<std::uint8_t, 22U> bytes = [] {
        std::array<std::uint8_t, 22U> value{};
        value[13] = 0x1FU; value[12] = 'A'; value[11] = 'A'; value[10] = 'A';
        for (std::size_t p : {8U, 6U, 4U, 2U, 0U}) { value[p] = 0U; value[p + 1U] = 0xF0U; }
        value[14] = 0x16U; value[17] = 0x08U; value[18] = 71U;
        return value;
    }();
};

int main() {
    TestSource source;
    BoundedReader code(source, 0U, 4U);
    CxiProcessImagePlan plan{};
    plan.segments[0] = CxiCodeSegment{0x00100000U, 1U, 2U, 0x1000U};
    plan.segments[2] = CxiCodeSegment{0x00102000U, 1U, 2U, 0x1000U};
    plan.bssSizeBytes = 4U;
    plan.stackSizeBytes = 0x1000U;
    plan.expandedCodeBytes = 4U;
    plan.totalReservedBytes = 0x3000U;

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

    CompressedTestSource compressedSource;
    BoundedReader compressedCode(compressedSource, 0U, compressedSource.sizeBytes());
    CxiProcessImagePlan compressedPlan{};
    compressedPlan.segments[0] = CxiCodeSegment{0x00100000U, 1U, 93U, 0x1000U};
    compressedPlan.stackSizeBytes = 0x1000U;
    compressedPlan.totalReservedBytes = 0x2000U;
    compressedPlan.compressedCode = true;
    compressedPlan.expandedCodeBytes = 93U;
    std::array<std::uint8_t, 93U> compressedScratch{};
    std::array<std::uint8_t, 93U> compressedDestination{};
    assert(loadPlannedCxiImage(compressedPlan, compressedCode, compressedScratch.data(), compressedScratch.size(), compressedDestination.data(), compressedDestination.size(), loaded) == CxiImageLoadStatus::kLoaded);
    for (const auto value : compressedDestination) assert(value == 'A');
    const auto preserved = loaded.codeBytes;

    // A malformed compressed footer must not publish partial output or state.
    CompressedTestSource malformedSource = compressedSource;
    malformedSource.bytes[17] = 0U; // invalid backward-LZ top bound
    BoundedReader malformedCode(malformedSource, 0U, malformedSource.sizeBytes());
    compressedDestination.fill(0x6BU);
    assert(loadPlannedCxiImage(compressedPlan, malformedCode,
                               compressedScratch.data(), compressedScratch.size(),
                               compressedDestination.data(), compressedDestination.size(),
                               loaded) == CxiImageLoadStatus::kInvalidInput);
    assert(loaded.codeBytes == preserved);
    for (const auto value : compressedDestination) assert(value == 0x6BU);
    compressedPlan.expandedCodeBytes = 92U;
    assert(loadPlannedCxiImage(compressedPlan, compressedCode, compressedScratch.data(), compressedScratch.size(), compressedDestination.data(), compressedDestination.size(), loaded) == CxiImageLoadStatus::kInvalidInput);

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

    TestSource failing(true);
    BoundedReader unreadable(failing, 0U, 4U);
    assert(loadPlannedCxiImage(plan, unreadable, scratch.data(), scratch.size(),
                               destination.data(), destination.size(), loaded) ==
           CxiImageLoadStatus::kReadFailure);
    assert(loaded.codeBytes == preserved);
    for (const auto value : destination) assert(value == 0x5AU);
    return 0;
}
