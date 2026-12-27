#include "cxi_process_access_policy.h"

#include <cassert>
#include <cstdint>

using namespace cyber3ds;

int main() {
    CxiProcessImagePlan plan{};
    plan.segments[0] = {0x1000U, 1U, 0x800U, 0x1000U};
    plan.segments[1] = {0x3000U, 1U, 0x400U, 0x1000U};
    plan.segments[2] = {0x5000U, 2U, 0x1000U, 0x2000U};
    plan.stackSizeBytes = 0x1000U;

    CxiProcessAccessPolicy policy{};
    assert(!policy.valid());
    assert(!policy.allows(0x1000U, 4U, CxiGuestAccess::kRead));
    assert(policy.initialize(plan, 0x8000U));
    assert(policy.valid());

    assert(policy.allows(0x1000U, 4U, CxiGuestAccess::kRead));
    assert(policy.allows(0x1000U, 4U, CxiGuestAccess::kExecute));
    assert(!policy.allows(0x1000U, 4U, CxiGuestAccess::kWrite));
    assert(policy.allows(0x3000U, 4U, CxiGuestAccess::kRead));
    assert(!policy.allows(0x3000U, 4U, CxiGuestAccess::kExecute));
    assert(!policy.allows(0x3000U, 4U, CxiGuestAccess::kWrite));
    assert(policy.allows(0x5000U, 4U, CxiGuestAccess::kRead));
    assert(policy.allows(0x5000U, 4U, CxiGuestAccess::kWrite));
    assert(!policy.allows(0x5000U, 4U, CxiGuestAccess::kExecute));
    assert(policy.allows(0x6FFFU, 1U, CxiGuestAccess::kWrite));
    assert(!policy.allows(0x7000U, 1U, CxiGuestAccess::kRead));
    assert(policy.allows(0x8000U, 4U, CxiGuestAccess::kRead));
    assert(policy.allows(0x8000U, 4U, CxiGuestAccess::kWrite));
    assert(!policy.allows(0x8000U, 4U, CxiGuestAccess::kExecute));
    assert(!policy.allows(0x8FFFU, 2U, CxiGuestAccess::kRead));
    assert(!policy.allows(0xFFFFFFFFU, 2U, CxiGuestAccess::kRead));

    auto overlap = plan;
    overlap.segments[2].virtualAddress = 0x8000U;
    assert(!policy.initialize(overlap, 0x8000U));
    // A failed replacement must revoke every permission from the old plan.
    assert(!policy.valid());
    assert(!policy.allows(0x1000U, 4U, CxiGuestAccess::kExecute));
    assert(!policy.allows(0x5000U, 4U, CxiGuestAccess::kWrite));

    // A valid policy can be initialized again after the failed replacement.
    assert(policy.initialize(plan, 0x8000U));
    assert(policy.allows(0x1000U, 4U, CxiGuestAccess::kExecute));

    auto invalid = plan;
    invalid.stackSizeBytes = 0U;
    assert(!policy.initialize(invalid, 0x8000U));
    assert(!policy.valid());
    assert(!policy.allows(0x5000U, 4U, CxiGuestAccess::kWrite));

    CxiProcessAccessPolicy top{};
    auto topPlan = plan;
    topPlan.segments[0] = {};
    topPlan.segments[1] = {};
    topPlan.segments[2] = {0xFFFFE000U, 2U, 0x2000U, 0x2000U};
    topPlan.stackSizeBytes = 0x1000U;
    assert(top.initialize(topPlan, 0xFFFFD000U));
    assert(top.valid());
    assert(top.allows(0xFFFFE000U, 4U, CxiGuestAccess::kRead));
    assert(top.allows(0xFFFFE000U, 4U, CxiGuestAccess::kWrite));
    assert(!top.allows(0xFFFFE000U, 4U, CxiGuestAccess::kExecute));
    assert(top.allows(0xFFFFD000U, 0x1000U, CxiGuestAccess::kWrite));
    assert(!top.allows(0xFFFFFFFFU, 2U, CxiGuestAccess::kWrite));
    return 0;
}
