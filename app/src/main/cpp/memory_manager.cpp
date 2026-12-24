#include "memory_manager.h"

namespace cyber3ds {

MemoryBudget::MemoryBudget(std::size_t limitBytes) noexcept
    : limitBytes_(limitBytes), reservedBytes_(0) {}

bool MemoryBudget::tryReserve(std::size_t bytes) noexcept {
    if (bytes > limitBytes_ - reservedBytes_) {
        return false;
    }
    reservedBytes_ += bytes;
    return true;
}

bool MemoryBudget::tryRelease(std::size_t bytes) noexcept {
    if (bytes > reservedBytes_) return false;
    reservedBytes_ -= bytes;
    return true;
}

void MemoryBudget::release(std::size_t bytes) noexcept {
    reservedBytes_ = (bytes > reservedBytes_) ? 0 : reservedBytes_ - bytes;
}

std::size_t MemoryBudget::limitBytes() const noexcept {
    return limitBytes_;
}

std::size_t MemoryBudget::reservedBytes() const noexcept {
    return reservedBytes_;
}

std::size_t MemoryBudget::availableBytes() const noexcept {
    return limitBytes_ - reservedBytes_;
}

}  // namespace cyber3ds
