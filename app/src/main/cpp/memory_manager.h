#pragma once

#include <cstddef>

namespace cyber3ds {

// Tracks a memory budget without allocating the tracked memory itself.
// The caller must release every successful reservation.
class MemoryBudget final {
public:
    explicit MemoryBudget(std::size_t limitBytes) noexcept;

    bool tryReserve(std::size_t bytes) noexcept;
    void release(std::size_t bytes) noexcept;
    // Reject an excessive release without changing the budget.
    bool tryRelease(std::size_t bytes) noexcept;

    std::size_t limitBytes() const noexcept;
    std::size_t reservedBytes() const noexcept;
    std::size_t availableBytes() const noexcept;

private:
    std::size_t limitBytes_;
    std::size_t reservedBytes_;
};

}  // namespace cyber3ds
