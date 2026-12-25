#include "romfs_file_access.h"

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
static void put64(std::vector<std::uint8_t>& b, std::size_t p, std::uint64_t v) {
    put32(b, p, static_cast<std::uint32_t>(v));
    put32(b, p + 4U, static_cast<std::uint32_t>(v >> 32U));
}

int main() {
    std::vector<std::uint8_t> bytes(0x2000U, 0U);
    bytes[0]='I'; bytes[1]='V'; bytes[2]='F'; bytes[3]='C';
    put32(bytes, 4U, 0x10000U);
    put64(bytes, 0x3CU, 0x1000U);
    put64(bytes, 0x44U, 0x1000U);
    put32(bytes, 0x4CU, 12U);
    put32(bytes, 0x1000U, 0x28U);
    // Empty directory/hash tables; file metadata begins at 0x28.
    put32(bytes, 0x1000U + 0x1CU, 0x28U);
    put32(bytes, 0x1000U + 0x20U, 0x28U);
    put32(bytes, 0x1000U + 0x24U, 0x50U);
    const std::size_t fileRecord = 0x1000U + 0x28U;
    put64(bytes, fileRecord + 8U, 0U);
    put64(bytes, fileRecord + 0x10U, 4U);
    put32(bytes, fileRecord + 0x1CU, 4U);
    bytes[fileRecord + 0x20U] = 't'; bytes[fileRecord + 0x21U] = 0U;
    bytes[fileRecord + 0x22U] = 'e'; bytes[fileRecord + 0x23U] = 0U;
    bytes[0x1000U + 0x50U] = 0x11U;
    bytes[0x1000U + 0x51U] = 0x22U;
    bytes[0x1000U + 0x52U] = 0x33U;
    bytes[0x1000U + 0x53U] = 0x44U;

    MemoryByteSource source(bytes.data(), bytes.size());
    BoundedReader section(source, 0U, bytes.size());
    RomFsInfo info{};
    assert(inspectRomFs(section, info) == RomFsStatus::kValid);
    RomFsFileRecord file{};
    assert(readRomFsFileRecord(section, info, 0U, file));

    std::array<char16_t, 2U> name{};
    std::size_t written = 99U;
    assert(readRomFsNameUtf16(section, info, file.nameOffsetInLevel3,
        file.nameLengthBytes, name.data(), name.size(), written) ==
        RomFsAccessStatus::kValid);
    assert(written == 2U && name[0] == u't' && name[1] == u'e');

    written = 77U;
    assert(readRomFsNameUtf16(section, info, file.nameOffsetInLevel3,
        file.nameLengthBytes, name.data(), 1U, written) ==
        RomFsAccessStatus::kBufferTooSmall);
    // Output count is reset on every call, including failures.
    assert(written == 0U);

    BoundedReader payload;
    assert(createRomFsFileReader(section, info, file, payload) ==
        RomFsAccessStatus::kValid);
    std::array<std::uint8_t, 4U> data{};
    assert(payload.read(0U, data.data(), data.size()));
    assert(data[0] == 0x11U && data[3] == 0x44U);

    BoundedReader unchanged;
    assert(createRomFsFileReader(section, info, file, unchanged) ==
        RomFsAccessStatus::kValid);
    RomFsFileRecord invalid = file;
    invalid.dataOffsetBytes = UINT64_MAX;
    assert(createRomFsFileReader(section, info, invalid, unchanged) ==
        RomFsAccessStatus::kInvalidMetadata);
    assert(unchanged.sizeBytes() == 4U);
    return 0;
}
