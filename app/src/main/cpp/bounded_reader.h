#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cyber3ds {

// Random-access source contract. Implementations may wrap a file descriptor,
// Android content stream, or memory; reads must be exact or return false.
class ByteSource {
public:
    virtual ~ByteSource() = default;
    virtual std::uint64_t sizeBytes() const noexcept = 0;
    virtual bool readAt(std::uint64_t offset, std::uint8_t* destination,
                        std::size_t length) const noexcept = 0;
};

// Restricts access to one validated region of a larger source. No allocation
// proportional to the game image is performed.
class BoundedReader {
public:
    BoundedReader() noexcept
        : source_(nullptr), base_(0U), length_(0U), valid_(false) {}

    BoundedReader(const ByteSource& source, std::uint64_t baseOffset,
                  std::uint64_t regionLength) noexcept
        : source_(&source), base_(baseOffset), length_(regionLength),
          valid_(baseOffset <= source.sizeBytes() &&
                 regionLength <= source.sizeBytes() - baseOffset) {}

    bool valid() const noexcept { return valid_; }
    std::uint64_t sizeBytes() const noexcept { return valid_ ? length_ : 0U; }
    std::uint64_t baseOffset() const noexcept { return base_; }
    const ByteSource* source() const noexcept { return source_; }

    bool read(std::uint64_t offset, std::uint8_t* destination,
              std::size_t length) const noexcept {
        if (!valid_ || source_ == nullptr) return false;
        if (length != 0U && destination == nullptr) return false;
        const std::uint64_t count = static_cast<std::uint64_t>(length);
        if (offset > length_ || count > length_ - offset) return false;
        if (count == 0U) return true;
        // Constructor's range check guarantees base_ + offset cannot overflow.
        return source_->readAt(base_ + offset, destination, length);
    }

private:
    const ByteSource* source_;
    std::uint64_t base_;
    std::uint64_t length_;
    bool valid_;
};

class MemoryByteSource final : public ByteSource {
public:
    MemoryByteSource(const std::uint8_t* data, std::size_t length) noexcept
        : data_(data), length_(length) {}

    std::uint64_t sizeBytes() const noexcept override {
        return static_cast<std::uint64_t>(length_);
    }

    bool readAt(std::uint64_t offset, std::uint8_t* destination,
                std::size_t length) const noexcept override {
        const std::uint64_t count = static_cast<std::uint64_t>(length);
        if ((length_ != 0U && data_ == nullptr) ||
            offset > length_ || count > static_cast<std::uint64_t>(length_) - offset ||
            (length != 0U && destination == nullptr)) return false;
        if (length != 0U)
            std::memmove(destination, data_ + static_cast<std::size_t>(offset), length);
        return true;
    }

private:
    const std::uint8_t* data_;
    std::size_t length_;
};

} // namespace cyber3ds
