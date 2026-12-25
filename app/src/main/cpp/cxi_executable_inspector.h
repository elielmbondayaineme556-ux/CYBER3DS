#pragma once

#include "bounded_reader.h"
#include "exheader_inspector.h"
#include "exefs_inspector.h"
#include "ncch_section_readers.h"

#include <array>
#include <cstdint>

namespace cyber3ds {

// This stage accepts an NCCH/CXI partition that the caller has already made
// readable/decrypted through a legitimate system environment. It performs no
// key handling, decryption, decompression, relocation, or process creation.
enum class CxiExecutableStatus : std::uint8_t {
    kValid,
    kInvalidPartition,
    kHeaderReadFailure,
    kInvalidNcch,
    kMissingExHeader,
    kInvalidExHeader,
    kInvalidSections,
    kInvalidExeFs,
    kCodeFileMissing,
    kInvalidCodeFile
};

struct CxiExecutableViews {
    NcchInfo ncch{};
    ExHeaderViews exHeader{};
    NcchSectionReaders sections{};
    ExeFsInfo exeFs{};
    BoundedReader code{};
};

// Builds a complete set of read-only views in a local candidate and publishes
// it only on success. Existing caller state is preserved on every failure.
inline CxiExecutableStatus inspectReadableCxiExecutable(
        const BoundedReader& partition, CxiExecutableViews& out) noexcept {
    if (!partition.valid() || partition.source() == nullptr)
        return CxiExecutableStatus::kInvalidPartition;

    std::array<std::uint8_t, 0x200U> header{};
    if (!partition.read(0U, header.data(), header.size()))
        return CxiExecutableStatus::kHeaderReadFailure;

    CxiExecutableViews candidate{};
    if (inspectNcchHeader(header.data(), header.size(),
                          partition.sizeBytes(), candidate.ncch) !=
        ThreeDsContainerStatus::kValid)
        return CxiExecutableStatus::kInvalidNcch;

    const ExHeaderStatus exHeaderStatus =
        inspectExHeader(partition, candidate.ncch, candidate.exHeader);
    if (exHeaderStatus == ExHeaderStatus::kMissingHeader)
        return CxiExecutableStatus::kMissingExHeader;
    if (exHeaderStatus != ExHeaderStatus::kValid)
        return CxiExecutableStatus::kInvalidExHeader;

    if (createNcchSectionReaders(partition, candidate.ncch,
                                 candidate.sections) !=
        NcchSectionReaderStatus::kValid ||
        !candidate.sections.hasExeFs)
        return CxiExecutableStatus::kInvalidSections;

    if (inspectExeFs(candidate.sections.exefs, candidate.exeFs) !=
        ExeFsStatus::kValid)
        return CxiExecutableStatus::kInvalidExeFs;

    const ExeFsFile* codeFile = nullptr;
    constexpr char kCodeName[] = ".code";
    for (const auto& file : candidate.exeFs.files) {
        if (!file.present) continue;
        bool matches = true;
        for (std::size_t i = 0U; i < file.name.size(); ++i) {
            const char expected = i < sizeof(kCodeName) ?
                kCodeName[i] : '\0';
            if (file.name[i] != expected) {
                matches = false;
                break;
            }
        }
        if (matches) {
            codeFile = &file;
            break;
        }
    }
    if (codeFile == nullptr) return CxiExecutableStatus::kCodeFileMissing;
    if (!createExeFsFileReader(candidate.sections.exefs, candidate.exeFs,
                               *codeFile, candidate.code) ||
        !candidate.code.valid() || candidate.code.sizeBytes() == 0U)
        return CxiExecutableStatus::kInvalidCodeFile;

    out = candidate;
    return CxiExecutableStatus::kValid;
}

} // namespace cyber3ds
