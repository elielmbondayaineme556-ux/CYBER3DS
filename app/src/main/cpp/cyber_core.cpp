#include "cyber_core.h"

#include <jni.h>

namespace cyber3ds {

CoreStatus getCoreStatus() noexcept {
    return {
        true,
        "0.6.0-dev",
        "Noyau initialisé ; backend d'émulation non implémenté"
    };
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
