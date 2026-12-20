#include "cyber_core.h"
#include "memory_manager.h"
#include "touch_input.h"
#include <string>
#include <jni.h>
namespace cyber3ds {
namespace {
constexpr std::size_t kPrototypeMemoryBudgetBytes = 16U * 1024U * 1024U;
MemoryBudget gMemoryBudget{kPrototypeMemoryBudgetBytes};
TouchInput gTouchInput;
}
CoreStatus getCoreStatus() noexcept {
    return {true, "0.35.0-dev",
        "Noyau natif prêt ; exécution limitée de sept formats Thumb-1 (LSL/LSR/ASR immédiats et opérations immédiates) ; aucun fetch Thumb ni émulation complète"};
}
const char* getMemoryManagerStatus() noexcept {
    return gMemoryBudget.limitBytes() == gMemoryBudget.availableBytes()
            ? "Gestionnaire mémoire prêt ; aucune réservation active"
            : "Gestionnaire mémoire prêt ; réservations suivies";
}
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetEngineVersion(JNIEnv* env, jobject) {
    const cyber3ds::CoreStatus status = cyber3ds::getCoreStatus();
    return env->NewStringUTF(status.version);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetCoreStatus(JNIEnv* env, jobject) {
    const cyber3ds::CoreStatus status = cyber3ds::getCoreStatus();
    return env->NewStringUTF(status.message);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetMemoryStatus(JNIEnv* env, jobject) {
    return env->NewStringUTF(cyber3ds::getMemoryManagerStatus());
}

#include "framebuffer.h"
#include <vector>
extern "C" JNIEXPORT jintArray JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativePreview(JNIEnv* env, jobject, jint screen) {
    if (screen != 0 && screen != 1) return nullptr;
    const std::size_t w = screen == 0 ? 400 : 320, h = 240;
    std::vector<std::uint8_t> rgba(w * h * 4);
    cyber3ds::Framebuffer fb;
    if (!fb.bind(rgba.data(), rgba.size(), w, h, w * 4)) return nullptr;
    fb.fillRect(0, 0, w, h, 0x182438FF);
    fb.fillRect(12, 12, w / 3, h / 3, screen == 0 ? 0x39A8FFFF : 0x36B888FF);
    fb.fillRect(w / 2, h / 2, w / 3, h / 3, 0xF4B942FF);
    fb.drawHorizontalLine(0, h / 2, w, 0xFFFFFFFF);
    std::vector<jint> argb(w * h);
    for (std::size_t i = 0; i < w * h; ++i) {
        const auto* p = rgba.data() + i * 4;
        argb[i] = static_cast<jint>((std::uint32_t(p[3]) << 24) | (std::uint32_t(p[0]) << 16) | (std::uint32_t(p[1]) << 8) | p[2]);
    }
    jintArray result = env->NewIntArray(static_cast<jsize>(argb.size()));
    if (result) env->SetIntArrayRegion(result, 0, static_cast<jsize>(argb.size()), argb.data());
    return result;
}

extern "C" JNIEXPORT void JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeUpdateTouch(JNIEnv*, jobject, jint x, jint y, jboolean pressed) {
    if (x < 0 || y < 0) return;
    cyber3ds::gTouchInput.update(static_cast<std::uint32_t>(x),
            static_cast<std::uint32_t>(y), pressed == JNI_TRUE);
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetTouchStatus(JNIEnv* env, jobject) {
    const cyber3ds::TouchState state = cyber3ds::gTouchInput.state();
    const std::string message = state.pressed
            ? "Entrée tactile native active — X=" + std::to_string(state.x)
                    + ", Y=" + std::to_string(state.y)
            : "Entrée tactile native inactive";
    return env->NewStringUTF(message.c_str());
}
