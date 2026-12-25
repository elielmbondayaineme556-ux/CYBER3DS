#include "romfs_lookup.h"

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

static void testNestedRomFsPath() {
    std::vector<std::uint8_t> bytes(0x2000U, 0U);
    bytes[0]='I'; bytes[1]='V'; bytes[2]='F'; bytes[3]='C';
    put32(bytes, 4U, 0x10000U);
    put64(bytes, 0x3CU, 0x1000U);
    put64(bytes, 0x44U, 0x1000U);
    put32(bytes, 0x4CU, 12U);

    const std::size_t h = 0x1000U;
    put32(bytes, h, 0x28U);
    put32(bytes, h + 4U, 0x28U); put32(bytes, h + 8U, 0U);
    put32(bytes, h + 0x0CU, 0x28U); put32(bytes, h + 0x10U, 0x3CU);
    put32(bytes, h + 0x14U, 0x64U); put32(bytes, h + 0x18U, 0U);
    put32(bytes, h + 0x1CU, 0x64U); put32(bytes, h + 0x20U, 0x30U);
    put32(bytes, h + 0x24U, 0x94U);

    // Root record points to the child directory record at offset 0x18.
    const std::size_t root = h + 0x28U;
    put32(bytes, root, 0xFFFFFFFFU);
    put32(bytes, root + 4U, 0xFFFFFFFFU);
    put32(bytes, root + 8U, 0x18U);
    put32(bytes, root + 0x0CU, 0xFFFFFFFFU);
    put32(bytes, root + 0x10U, 0xFFFFFFFFU);
    put32(bytes, root + 0x14U, 0U);

    // Child directory "assets" has one child file at file-record offset 0.
    const std::size_t child = h + 0x40U;
    put32(bytes, child, 0U);
    put32(bytes, child + 4U, 0xFFFFFFFFU);
    put32(bytes, child + 8U, 0xFFFFFFFFU);
    put32(bytes, child + 0x0CU, 0U);
    put32(bytes, child + 0x10U, 0xFFFFFFFFU);
    put32(bytes, child + 0x14U, 12U);
    const char16_t directoryName[] = {u'a',u's',u's',u'e',u't',u's'};
    for (std::size_t i = 0U; i < 6U; ++i) {
        bytes[h + 0x58U + i * 2U] =
            static_cast<std::uint8_t>(directoryName[i]);
        bytes[h + 0x59U + i * 2U] = 0U;
    }

    // File "data.bin" belongs to directory record 0x18.
    const std::size_t file = h + 0x64U;
    put32(bytes, file, 0x18U);
    put32(bytes, file + 4U, 0xFFFFFFFFU);
    put64(bytes, file + 8U, 0U);
    put64(bytes, file + 0x10U, 4U);
    put32(bytes, file + 0x18U, 0xFFFFFFFFU);
    put32(bytes, file + 0x1CU, 16U);
    const char16_t fileName[] =
        {u'd',u'a',u't',u'a',u'.',u'b',u'i',u'n'};
    for (std::size_t i = 0U; i < 8U; ++i) {
        bytes[h + 0x84U + i * 2U] =
            static_cast<std::uint8_t>(fileName[i]);
        bytes[h + 0x85U + i * 2U] = 0U;
    }
    bytes[h + 0x94U] = 0x11U;
    bytes[h + 0x95U] = 0x22U;
    bytes[h + 0x96U] = 0x33U;
    bytes[h + 0x97U] = 0x44U;

    MemoryByteSource source(bytes.data(), bytes.size());
    BoundedReader section(source, 0U, bytes.size());
    RomFsInfo info{};
    assert(inspectRomFs(section, info) == RomFsStatus::kValid);

    const char16_t assets[] = {u'a',u's',u's',u'e',u't',u's'};
    const char16_t dataBin[] =
        {u'd',u'a',u't',u'a',u'.',u'b',u'i',u'n'};
    const RomFsPathComponent path[] = {
        {assets, 6U}, {dataBin, 8U}
    };
    RomFsFileRecord resolved{};
    assert(resolveRomFsFilePath(section, info, 0U, path, 2U, resolved) ==
           RomFsLookupStatus::kFound);
    assert(resolved.dataSizeBytes == 4U);
    BoundedReader payload;
    assert(createRomFsFileReader(section, info, resolved, payload) ==
           RomFsAccessStatus::kValid);
    std::uint8_t actual[4]{};
    assert(payload.read(0U, actual, sizeof(actual)));
    assert(actual[0] == 0x11U && actual[3] == 0x44U);

    // Name reads must reset their output count on failure and report the
    // exact number of UTF-16 code units on success.
    char16_t decodedName[8]{};
    std::size_t decodedCount = 99U;
    assert(readRomFsNameUtf16(section, info, resolved.nameOffsetInLevel3,
        resolved.nameLengthBytes, decodedName, 8U, decodedCount) ==
        RomFsAccessStatus::kValid);
    assert(decodedCount == 8U && decodedName[0] == u'd' &&
           decodedName[7] == u'n');
    decodedCount = 99U;
    assert(readRomFsNameUtf16(section, info, resolved.nameOffsetInLevel3,
        resolved.nameLengthBytes, decodedName, 2U, decodedCount) ==
        RomFsAccessStatus::kBufferTooSmall);
    assert(decodedCount == 0U);

    // A malformed payload range must be rejected without replacing the
    // caller's previously valid bounded reader.
    RomFsFileRecord invalidPayload = resolved;
    invalidPayload.dataOffsetBytes = info.level3SizeBytes;
    invalidPayload.dataSizeBytes = 1U;
    assert(createRomFsFileReader(section, info, invalidPayload, payload) ==
           RomFsAccessStatus::kInvalidMetadata);
    std::uint8_t preserved[4]{};
    assert(payload.read(0U, preserved, sizeof(preserved)));
    assert(preserved[0] == 0x11U && preserved[3] == 0x44U);
}

int main() {
    testNestedRomFsPath();
    std::vector<std::uint8_t> bytes(0x2000U, 0U);
    bytes[0]='I'; bytes[1]='V'; bytes[2]='F'; bytes[3]='C';
    put32(bytes, 4U, 0x10000U);
    put64(bytes, 0x3CU, 0x1000U);
    put64(bytes, 0x44U, 0x1000U);
    put32(bytes, 0x4CU, 12U);
    const std::size_t h = 0x1000U;
    put32(bytes, h, 0x28U);
    // Directory hash table, directory metadata, file hash table, file metadata.
    put32(bytes, h + 4U, 0x28U); put32(bytes, h + 8U, 0U);
    put32(bytes, h + 0x0CU, 0x28U); put32(bytes, h + 0x10U, 0x18U);
    put32(bytes, h + 0x14U, 0x40U); put32(bytes, h + 0x18U, 0U);
    put32(bytes, h + 0x1CU, 0x40U); put32(bytes, h + 0x20U, 0x28U);
    put32(bytes, h + 0x24U, 0x68U);

    // Root directory record: first child file is at offset 0; no child dirs.
    const std::size_t dir = h + 0x28U;
    put32(bytes, dir, 0xFFFFFFFFU);
    put32(bytes, dir + 4U, 0xFFFFFFFFU);
    put32(bytes, dir + 8U, 0xFFFFFFFFU);
    put32(bytes, dir + 0x0CU, 0U);
    put32(bytes, dir + 0x10U, 0xFFFFFFFFU);
    put32(bytes, dir + 0x14U, 0U);

    // One file named "game", with a four-byte payload.
    const std::size_t file = h + 0x40U;
    put32(bytes, file, 0U);
    put32(bytes, file + 4U, 0xFFFFFFFFU);
    put64(bytes, file + 8U, 0U);
    put64(bytes, file + 0x10U, 4U);
    put32(bytes, file + 0x18U, 0xFFFFFFFFU);
    put32(bytes, file + 0x1CU, 8U);
    const char16_t chars[4] = {u'g',u'a',u'm',u'e'};
    for (std::size_t i=0U;i<4U;++i) {
        bytes[file + 0x20U + i*2U] = static_cast<std::uint8_t>(chars[i]);
        bytes[file + 0x21U + i*2U] = 0U;
    }
    bytes[h + 0x68U] = 0xA1U; bytes[h + 0x69U] = 0xB2U;
    bytes[h + 0x6AU] = 0xC3U; bytes[h + 0x6BU] = 0xD4U;

    MemoryByteSource source(bytes.data(), bytes.size());
    BoundedReader section(source, 0U, bytes.size());
    RomFsInfo info{};
    assert(inspectRomFs(section, info) == RomFsStatus::kValid);
    RomFsDirectoryRecord rootRecord{};
    assert(readRomFsDirectoryRecord(section, info, 0U, rootRecord));
    assert(rootRecord.recordOffset == 0U);

    const char16_t wanted[4] = {u'g',u'a',u'm',u'e'};
    RomFsDirectoryRecord childDirectory{};
    const char16_t absentDirectory[3] = {u'd',u'i',u'r'};
    assert(findRomFsDirectoryInDirectory(section, info, 0U,
        absentDirectory, 3U, childDirectory) == RomFsLookupStatus::kNotFound);
    RomFsFileRecord found{};
    assert(findRomFsFileInDirectory(section, info, 0U, wanted, 4U, found) ==
           RomFsLookupStatus::kFound);
    assert(found.dataSizeBytes == 4U);
    const RomFsPathComponent rootFilePath[] = {{wanted, 4U}};
    RomFsFileRecord pathFound{};
    assert(resolveRomFsFilePath(section, info, 0U, rootFilePath, 1U,
                                pathFound) == RomFsLookupStatus::kFound);
    assert(pathFound.dataSizeBytes == 4U);
    const std::uint64_t preservedSize = pathFound.dataSizeBytes;
    assert(resolveRomFsFilePath(section, info, 0U, nullptr, 0U,
                                pathFound) == RomFsLookupStatus::kInvalidMetadata);
    const RomFsPathComponent emptyComponent[] = {{nullptr, 0U}};
    assert(resolveRomFsFilePath(section, info, 0U, emptyComponent, 1U,
                                pathFound) == RomFsLookupStatus::kInvalidMetadata);
    assert(pathFound.dataSizeBytes == preservedSize);
    BoundedReader payload;
    assert(createRomFsFileReader(section, info, found, payload) ==
           RomFsAccessStatus::kValid);
    std::uint8_t data[4]{};
    assert(payload.read(0U, data, sizeof(data)));
    assert(data[0] == 0xA1U && data[3] == 0xD4U);

    const char16_t missing[3] = {u'n',u'o',u'p'};
    assert(findRomFsFileInDirectory(section, info, 0U, missing, 3U, found) ==
           RomFsLookupStatus::kNotFound);

    const std::uint64_t originalSize = found.dataSizeBytes;
    const char16_t invalidName[4] = {u'G',u'A',u'M',u'E'};
    assert(findRomFsFileInDirectory(section, info, 0U, invalidName, 4U, found) ==
           RomFsLookupStatus::kNotFound);
    assert(found.dataSizeBytes == originalSize);
    return 0;
}
