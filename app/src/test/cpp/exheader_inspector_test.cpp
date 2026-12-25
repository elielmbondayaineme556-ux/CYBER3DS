#include "exheader_inspector.h"

#include <array>
#include <cassert>
#include <cstdint>

using namespace cyber3ds;

class FailingSource final : public ByteSource {
public:
    std::uint64_t sizeBytes() const noexcept override { return 0x800U; }
    bool readAt(std::uint64_t offset, std::uint8_t* destination,
                std::size_t length) const noexcept override {
        if (offset >= 0x5FFU || length > 0x5FFU - offset) return false;
        for (std::size_t i = 0; i < length; ++i)
            destination[i] = 0U;
        return true;
    }
};

int main() {
    std::array<std::uint8_t, 0x800U> bytes{};
    MemoryByteSource source(bytes.data(), bytes.size());
    BoundedReader partition(source, 0U, bytes.size());

    NcchInfo ncch{};
    ExHeaderViews views{};
    assert(inspectExHeader(partition, ncch, views) ==
           ExHeaderStatus::kMissingHeader);

    ncch.exHeaderSizeBytes = 0x3FFU;
    assert(inspectExHeader(partition, ncch, views) ==
           ExHeaderStatus::kInvalidDeclaredSize);

    ncch.exHeaderSizeBytes = 0x400U;
    ncch.contentSizeBytes = bytes.size();
    assert(inspectExHeader(partition, ncch, views) == ExHeaderStatus::kValid);
    assert(views.totalSizeBytes == 0x400U);
    assert(views.systemControlInfo.baseOffset() == 0x200U);
    assert(views.accessControlInfo.baseOffset() == 0x400U);
    assert(views.systemControlInfo.sizeBytes() == 0x200U);
    assert(views.accessControlInfo.sizeBytes() == 0x200U);

    BoundedReader shortPartition(source, 0U, 0x5FFU);
    assert(inspectExHeader(shortPartition, ncch, views) ==
           ExHeaderStatus::kInvalidDeclaredSize);
    // Failed inspections must not partially replace a previously valid view.
    assert(views.totalSizeBytes == 0x400U);
    assert(views.systemControlInfo.baseOffset() == 0x200U);
    assert(views.accessControlInfo.baseOffset() == 0x400U);

    BoundedReader emptyReader;
    assert(inspectExHeader(emptyReader, ncch, views) ==
           ExHeaderStatus::kInvalidReader);
    assert(views.totalSizeBytes == 0x400U);

    FailingSource failing;
    BoundedReader unreadable(failing, 0U, failing.sizeBytes());
    assert(inspectExHeader(unreadable, ncch, views) ==
           ExHeaderStatus::kReadFailure);
    return 0;
}
