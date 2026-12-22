#include "cyber_core.h"
#include "memory_manager.h"
#include "touch_input.h"
#include "input_state.h"
#include "input_snapshot.h"
#include <string>
#include <jni.h>
namespace cyber3ds {
namespace {
constexpr std::size_t kPrototypeMemoryBudgetBytes = 16U * 1024U * 1024U;
MemoryBudget gMemoryBudget{kPrototypeMemoryBudgetBytes};
TouchInput gTouchInput;
InputState gInputState;
}
CoreStatus getCoreStatus() noexcept {
    return {true, "0.59.0-dev",
        "Noyau natif prêt ; instantané combiné des commandes tactiles et boutons ; exécution CPU encore partielle, aucune émulation 3DS complète"};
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
#include "dual_screen_display.h"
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

extern "C" JNIEXPORT jintArray JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeDualScreenPreview(JNIEnv* env, jobject) {
    constexpr std::size_t topWidth = 400U, bottomWidth = 320U;
    constexpr std::size_t height = 240U, outputWidth = 400U, outputHeight = 480U;
    std::vector<std::uint8_t> top(topWidth * height * 4U);
    std::vector<std::uint8_t> bottom(bottomWidth * height * 4U);
    std::vector<std::uint8_t> output(outputWidth * outputHeight * 4U);
    cyber3ds::Framebuffer topFrame, bottomFrame;
    if (!topFrame.bind(top.data(), top.size(), topWidth, height, topWidth * 4U) ||
        !bottomFrame.bind(bottom.data(), bottom.size(), bottomWidth, height, bottomWidth * 4U))
        return nullptr;
    topFrame.fillRect(0U, 0U, topWidth, height, 0x182438FFU);
    topFrame.fillRect(12U, 12U, 130U, 80U, 0x39A8FFFFU);
    topFrame.drawHorizontalLine(0U, 120U, topWidth, 0xFFFFFFFFU);
    bottomFrame.fillRect(0U, 0U, bottomWidth, height, 0x182438FFU);
    bottomFrame.fillRect(12U, 12U, 100U, 80U, 0x36B888FFU);
    bottomFrame.fillRect(160U, 120U, 100U, 80U, 0xF4B942FFU);
    if (!cyber3ds::composeDualScreens(top.data(), top.size(), topWidth * 4U,
            bottom.data(), bottom.size(), bottomWidth * 4U,
            output.data(), output.size(), outputWidth * 4U))
        return nullptr;
    std::vector<jint> pixels(outputWidth * outputHeight);
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        const auto* pixel = output.data() + i * 4U;
        pixels[i] = static_cast<jint>((std::uint32_t(pixel[3]) << 24U) |
                (std::uint32_t(pixel[0]) << 16U) |
                (std::uint32_t(pixel[1]) << 8U) | pixel[2]);
    }
    jintArray result = env->NewIntArray(static_cast<jsize>(pixels.size()));
    if (result) env->SetIntArrayRegion(result, 0, static_cast<jsize>(pixels.size()), pixels.data());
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

extern "C" JNIEXPORT void JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeUpdateButtons(JNIEnv*, jobject, jint mask) {
    cyber3ds::gInputState.setButtons(static_cast<std::uint32_t>(mask));
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetInputStatus(JNIEnv* env, jobject) {
    const std::string message = "Masque des boutons natifs : 0x"
            + [] (std::uint32_t value) {
                constexpr char digits[] = "0123456789ABCDEF";
                std::string out(8, '0');
                for (int i = 7; i >= 0; --i) {
                    out[static_cast<std::size_t>(i)] = digits[value & 0xFU];
                    value >>= 4U;
                }
                return out;
            }(cyber3ds::gInputState.buttonMask());
    return env->NewStringUTF(message.c_str());
}
extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetInputSnapshot(JNIEnv* env, jobject) {
    const cyber3ds::InputSnapshot snapshot =
            cyber3ds::captureInputSnapshot(cyber3ds::gInputState, cyber3ds::gTouchInput);
    const std::string message = "Entrées combinées — boutons=0x"
            + [] (std::uint32_t value) {
                constexpr char digits[] = "0123456789ABCDEF";
                std::string out(8, '0');
                for (int i = 7; i >= 0; --i) {
                    out[static_cast<std::size_t>(i)] = digits[value & 0xFU];
                    value >>= 4U;
                }
                return out;
            }(snapshot.buttons)
            + ", tactile=" + (snapshot.touch.pressed ? "actif" : "inactif")
            + ", X=" + std::to_string(snapshot.touch.x)
            + ", Y=" + std::to_string(snapshot.touch.y);
    return env->NewStringUTF(message.c_str());
}
