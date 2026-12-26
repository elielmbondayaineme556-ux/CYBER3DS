#include "exefs_inspector.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace cyber3ds;

static void put32(std::vector<std::uint8_t>& b, std::size_t p, std::uint32_t v) {
    for (unsigned i = 0U; i < 4U; ++i)
        b[p + i] = static_cast<std::uint8_t>(v >> (i * 8U));
}

static std::vector<std::uint8_t> validImage() {
    std::vector<std::uint8_t> image(0x240U, 0U);
    image[0] = 'c'; image[1] = 'o'; image[2] = 'd'; image[3] = 'e';
    put32(image, 8U, 0U);
    put32(image, 12U, 0x20U);
    return image;
}

class FailingSource final : public ByteSource {
public:
    std::uint64_t sizeBytes() const noexcept override { return 0x400U; }
    bool readAt(std::uint64_t, std::uint8_t*, std::size_t) const noexcept override {
        return false;
    }
};

int main() {
    ExeFsInfo info{};
    assert(inspectExeFs(nullptr, 0U, info) == ExeFsStatus::kInvalidBuffer);
    std::vector<std::uint8_t> shortHeader(0x1FFU, 0U);
    assert(inspectExeFs(shortHeader.data(), shortHeader.size(), info) ==
           ExeFsStatus::kTruncatedHeader);

    auto image = validImage();
    assert(inspectExeFs(image.data(), image.size(), info) == ExeFsStatus::kValid);
    assert(info.fileCount == 1U);
    assert(info.files[0].present && info.files[0].sizeBytes == 0x20U);
    assert(info.dataSizeBytes == 0x40U);

    // The bounded-reader path inspects only the 0x200-byte header and keeps
    // the rest of the ExeFS section out of memory.
    MemoryByteSource source(image.data(), image.size());
    BoundedReader section(source, 0U, image.size());
    ExeFsInfo streamedInfo{};
    assert(inspectExeFs(section, streamedInfo) == ExeFsStatus::kValid);
    assert(streamedInfo.fileCount == 1U);
    assert(streamedInfo.dataSizeBytes == 0x40U);

    // A file reader exposes only the selected ExeFS payload without copying it.
    image[0x200U] = 0xC3U;
    image[0x201U] = 0x5AU;
    MemoryByteSource fileSource(image.data(), image.size());
    BoundedReader fileSection(fileSource, 0U, image.size());
    ExeFsInfo fileInfo{};
    assert(inspectExeFs(fileSection, fileInfo) == ExeFsStatus::kValid);
    BoundedReader fileReader;
    assert(createExeFsFileReader(fileSection, fileInfo, fileInfo.files[0], fileReader));
    assert(fileReader.sizeBytes() == 0x20U);
    std::array<std::uint8_t, 2U> payload{};
    assert(fileReader.read(0U, payload.data(), payload.size()));
    assert(payload[0] == 0xC3U && payload[1] == 0x5AU);

    const auto preservedReaderSize = fileReader.sizeBytes();
    ExeFsFile invalidFile = fileInfo.files[0];
    invalidFile.offsetBytes = 0x40U;
    assert(!createExeFsFileReader(fileSection, fileInfo, invalidFile, fileReader));
    assert(fileReader.sizeBytes() == preservedReaderSize);
    invalidFile = fileInfo.files[0];
    invalidFile.present = false;
    assert(!createExeFsFileReader(fileSection, fileInfo, invalidFile, fileReader));
    assert(fileReader.sizeBytes() == preservedReaderSize);

    // An in-range but caller-forged descriptor is not an inspected ExeFS entry.
    invalidFile = fileInfo.files[0];
    invalidFile.name[0] = 'f';
    invalidFile.offsetBytes = 0U;
    invalidFile.sizeBytes = 0x10U;
    invalidFile.present = true;
    assert(!createExeFsFileReader(fileSection, fileInfo, invalidFile, fileReader));
    assert(fileReader.sizeBytes() == preservedReaderSize);

    BoundedReader truncatedSection(source, 0U, 0x1FFU);
    assert(inspectExeFs(truncatedSection, streamedInfo) ==
           ExeFsStatus::kTruncatedHeader);

    // Invalid readers and short reads must not overwrite previously valid output.
    ExeFsInfo preservedInfo{};
    assert(inspectExeFs(image.data(), image.size(), preservedInfo) ==
           ExeFsStatus::kValid);
    const auto preservedCount = preservedInfo.fileCount;
    const auto preservedSize = preservedInfo.dataSizeBytes;
    BoundedReader emptyReader;
    assert(inspectExeFs(emptyReader, preservedInfo) == ExeFsStatus::kInvalidBuffer);
    assert(preservedInfo.fileCount == preservedCount);
    assert(preservedInfo.dataSizeBytes == preservedSize);

    FailingSource failingSource;
    BoundedReader failingSection(failingSource, 0U, 0x400U);
    assert(inspectExeFs(failingSection, preservedInfo) == ExeFsStatus::kInvalidBuffer);
    assert(preservedInfo.fileCount == preservedCount);
    assert(preservedInfo.dataSizeBytes == preservedSize);

    auto outOfBounds = image;
    put32(outOfBounds, 12U, 0x41U);
    assert(inspectExeFs(outOfBounds.data(), outOfBounds.size(), info) ==
           ExeFsStatus::kEntryOutOfBounds);

    auto overlap = image;
    overlap[0x10U] = 'd'; overlap[0x11U] = 'a'; overlap[0x12U] = 't';
    put32(overlap, 0x18U, 0x10U);
    put32(overlap, 0x1CU, 0x10U);
    assert(inspectExeFs(overlap.data(), overlap.size(), info) ==
           ExeFsStatus::kOverlappingEntries);

    auto duplicate = image;
    duplicate[0x10U] = 'c'; duplicate[0x11U] = 'o';
    duplicate[0x12U] = 'd'; duplicate[0x13U] = 'e';
    put32(duplicate, 0x18U, 0x20U);
    put32(duplicate, 0x1CU, 0x10U);
    assert(inspectExeFs(duplicate.data(), duplicate.size(), info) ==
           ExeFsStatus::kDuplicateName);

    auto malformedEmpty = std::vector<std::uint8_t>(0x210U, 0U);
    put32(malformedEmpty, 8U, 1U);
    assert(inspectExeFs(malformedEmpty.data(), malformedEmpty.size(), info) ==
           ExeFsStatus::kInvalidEntry);
    return 0;
}
