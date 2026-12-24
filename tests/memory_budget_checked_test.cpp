#include "../app/src/main/cpp/memory_manager.h"
#include <cassert>
#include <limits>

int main() {
    cyber3ds::MemoryBudget budget(16);
    assert(budget.tryReserve(10));
    assert(!budget.tryReserve(7));
    assert(!budget.tryReserve(std::numeric_limits<std::size_t>::max()));
    assert(!budget.tryRelease(11));
    assert(budget.reservedBytes() == 10);
    assert(budget.tryRelease(4));
    assert(budget.availableBytes() == 10);
    assert(budget.tryRelease(6));
    assert(!budget.tryRelease(1));
    assert(budget.tryReserve(16));
    assert(budget.availableBytes() == 0);
    assert(budget.tryRelease(16));
    return 0;
}
