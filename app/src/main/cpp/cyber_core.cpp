#include "cyber_core.h"
#include "memory_manager.h"

#include <jni.h>

namespace cyber3ds {
namespace {
constexpr std::size_t kPrototypeMemoryBudgetBytes = 16U * 1024U * 1024U;
MemoryBudget gMemoryBudget{kPrototypeMemoryBudgetBytes};
}

CoreStatus getCoreStatus() noexcept {
    return {
        true,
        "0.26.0-dev",
        "Noyau natif prêt ; exécution A32 bornée avec tests de branchements avant et arrière B/BL, sans émulation complète de jeu"
    };
}

const char* getMemoryManagerStatus() noexcept {
    return gMemoryBudget.limitBytes() == gMemoryBudget.availableBytes()
            ? "Gestionnaire mémoire prêt ; aucune réservation active"
            : "Gestionnaire mémoire prêt ; réservations suivies";
}
}  // namespace cyber3ds

extern "C"
JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetEngineVersion(
        JNIEnv* env, jobject /* thiz */) {
    const cyber3ds::CoreStatus status = cyber3ds::getCoreStatus();
    return env->NewStringUTF(status.version);
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetCoreStatus(
        JNIEnv* env, jobject /* thiz */) {
    const cyber3ds::CoreStatus status = cyber3ds::getCoreStatus();
    return env->NewStringUTF(status.message);
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetMemoryStatus(
        JNIEnv* env, jobject /* thiz */) {
    return env->NewStringUTF(cyber3ds::getMemoryManagerStatus());
}
