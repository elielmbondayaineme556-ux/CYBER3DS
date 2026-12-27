#include "../app/src/main/cpp/cxi_process_run.h"
#include <cassert>

int main() {
    using namespace cyber3ds;
    CxiLoadedProcessImage image{};
    CxiArmMemoryView memory(image, nullptr, 0);
    CxiProcessControlBlock process{};
    ArmExceptionContext exceptions{};
    ArmInterruptLines lines[1]{};
    auto result = runCxiProcessSlice(process, memory, exceptions, lines, 1, 1, 0);
    assert(result.status == CxiProcessRunStatus::kInvalidState);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kEmpty);
    process.context.ready = true;
    assert(adoptCxiProcessContext(process.context, process) == CxiProcessLifecycleResult::kOk);
    assert(startCxiProcess(process) == CxiProcessLifecycleResult::kOk);
    result = runCxiProcessSlice(process, memory, exceptions, lines, 1, 1, 0);
    assert(result.status == CxiProcessRunStatus::kInvalidArguments);
    assert(process.lifecycle.state == CxiProcessLifecycleState::kRunning);
    assert(process.lifecycle.completedCycles == 0);
    assert(process.lifecycle.dispatchedServices == 0);
}
