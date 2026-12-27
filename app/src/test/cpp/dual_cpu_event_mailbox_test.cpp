#include "dual_cpu_event_mailbox.h"

#include <cassert>

int main() {
    using namespace cyber3ds;

    DualCpuEventMailbox mailbox{};
    assert(!mailbox.pendingFor(CpuId::Arm9));
    assert(!mailbox.pendingFor(CpuId::Arm11));
    assert(!mailbox.consume(CpuId::Arm9));
    assert(!mailbox.consume(CpuId::Arm11));

    // ARM9 signals ARM11; the event must not appear on ARM9's own side.
    mailbox.signalOther(CpuId::Arm9);
    assert(!mailbox.pendingFor(CpuId::Arm9));
    assert(mailbox.pendingFor(CpuId::Arm11));
    assert(!mailbox.consume(CpuId::Arm9));

    // Multiple notifications coalesce into one pending event.
    mailbox.signalOther(CpuId::Arm9);
    mailbox.signalOther(CpuId::Arm9);
    assert(mailbox.consume(CpuId::Arm11));
    assert(!mailbox.pendingFor(CpuId::Arm11));
    assert(!mailbox.consume(CpuId::Arm11));

    // Reverse direction is independent.
    mailbox.signalOther(CpuId::Arm11);
    assert(mailbox.pendingFor(CpuId::Arm9));
    assert(!mailbox.pendingFor(CpuId::Arm11));
    assert(mailbox.consume(CpuId::Arm9));
    assert(!mailbox.consume(CpuId::Arm9));

    // Both directions may be pending simultaneously.
    mailbox.signalOther(CpuId::Arm9);
    mailbox.signalOther(CpuId::Arm11);
    assert(mailbox.pendingFor(CpuId::Arm9));
    assert(mailbox.pendingFor(CpuId::Arm11));
    mailbox.reset();
    assert(!mailbox.pendingFor(CpuId::Arm9));
    assert(!mailbox.pendingFor(CpuId::Arm11));
    assert(!mailbox.consume(CpuId::Arm9));
    assert(!mailbox.consume(CpuId::Arm11));
    return 0;
}
