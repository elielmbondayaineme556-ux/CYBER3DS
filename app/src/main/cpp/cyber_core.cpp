#include "cyber_core.h"
#include "memory_manager.h"
#include "touch_input.h"
#include "input_state.h"
#include "input_snapshot.h"
#include "audio_pcm_queue.h"
#include <string>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <mutex>
#include <jni.h>
#include "three_dsx_inspector.h"
#include "three_dsx_process_session.h"
#include "three_dsx_service_session.h"
#include "prototype_display_service.h"
#include "dual_screen_display.h"
#include "cxi_image_preparation.h"
#include "cxi_process_step.h"
#include "arm_interrupt_program_run.h"
#include <array>
#include <vector>
#include <new>
namespace cyber3ds {
namespace {
std::string formatGuestAddress(std::uint32_t address) {
    char buffer[11];
    std::snprintf(buffer, sizeof(buffer), "0x%08X", static_cast<unsigned int>(address));
    return buffer;
}
constexpr std::size_t kPrototypeMemoryBudgetBytes = 16U * 1024U * 1024U;
MemoryBudget gMemoryBudget{kPrototypeMemoryBudgetBytes};
PcmQueue gAudioQueue{44100U, 1U};
std::mutex gAudioMutex;
// Last completed synthetic 3DSX frame; guarded across worker and UI threads.
std::mutex gPrototypeFrameMutex;
std::vector<jint> gPrototypeFrame;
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
Java_com_nexora_cyber3ds_MainActivity_nativeInspectThreeDsx(JNIEnv* env, jobject,
        jbyteArray fileBytes) {
    if (fileBytes == nullptr) return env->NewStringUTF("Fichier vide ou invalide.");
    const jsize length = env->GetArrayLength(fileBytes);
    if (length <= 0 || length > 32 * 1024 * 1024)
        return env->NewStringUTF("Taille invalide : limite de 32 Mo.");
    jbyte* raw = env->GetByteArrayElements(fileBytes, nullptr);
    if (raw == nullptr) return env->NewStringUTF("Mémoire insuffisante pour lire le fichier.");
    cyber3ds::ThreeDsxInfo info{};
    const auto status = cyber3ds::inspectThreeDsx(
            reinterpret_cast<const std::uint8_t*>(raw),
            static_cast<std::size_t>(length), info);
    env->ReleaseByteArrayElements(fileBytes, raw, JNI_ABORT);
    if (status != cyber3ds::ThreeDsxStatus::kValid) {
        const std::string message = "Fichier 3DSX refusé par le vérificateur (code "
                + std::to_string(static_cast<unsigned int>(status)) + ").";
        return env->NewStringUTF(message.c_str());
    }
    const std::string message = "Fichier 3DSX valide.\n"
            "Code : " + std::to_string(info.codeSize) + " octets\n"
            "Données en lecture seule : " + std::to_string(info.readOnlySize) + " octets\n"
            "Données : " + std::to_string(info.dataSize) + " octets\n"
            "BSS : " + std::to_string(info.bssSize) + " octets\n"
            "Relocalisations : " + std::to_string(info.totalRelocationEntries)
            + "\nInspection terminée : le programme n'est pas encore exécuté.";
    return env->NewStringUTF(message.c_str());
}

// Human-readable relocation status for Android diagnostics.
static const char* relocationStatusName(cyber3ds::ThreeDsxRelocationStatus status) noexcept {
    using S = cyber3ds::ThreeDsxRelocationStatus;
    switch (status) {
        case S::kApplied: return "appliquee";
        case S::kInvalidFile: return "fichier invalide";
        case S::kInvalidBuffers: return "tampons invalides";
        case S::kInsufficientCapacity: return "capacite insuffisante";
        case S::kInvalidSegmentBases: return "bases de segments invalides";
        case S::kUnsupportedRelocationHeader: return "type de table non pris en charge";
        case S::kInvalidRelocationTable: return "table invalide";
        case S::kInvalidRelocationType: return "type de relocation invalide";
        case S::kTargetOutsideSegments: return "cible hors des segments";
        case S::kRelativeOffsetOutOfRange: return "deplacement relatif hors limites";
        case S::kOverlappingRelocations: return "relocations superposees";
    }
    return "statut inconnu";
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeRunThreeDsx(JNIEnv* env, jobject,
        jbyteArray fileBytes) {
    { std::lock_guard<std::mutex> lock(cyber3ds::gPrototypeFrameMutex); cyber3ds::gPrototypeFrame.clear(); }
    if (fileBytes == nullptr) return env->NewStringUTF("Fichier 3DSX absent.");
    const jsize length = env->GetArrayLength(fileBytes);
    if (length <= 0 || length > 32 * 1024 * 1024)
        return env->NewStringUTF("Taille invalide : limite de 32 Mo.");
    jbyte* raw = env->GetByteArrayElements(fileBytes, nullptr);
    if (raw == nullptr) return env->NewStringUTF("Mémoire insuffisante pour lire le fichier.");
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(raw);
    cyber3ds::ThreeDsxInfo info{};
    const auto inspected = cyber3ds::inspectThreeDsx(bytes, static_cast<std::size_t>(length), info);
    if (inspected != cyber3ds::ThreeDsxStatus::kValid) {
        env->ReleaseByteArrayElements(fileBytes, raw, JNI_ABORT);
        const std::string message = "Fichier 3DSX invalide (code "
                + std::to_string(static_cast<unsigned int>(inspected)) + ").";
        return env->NewStringUTF(message.c_str());
    }
    bool bytesReleased = false;
    try {
        // Bound guest allocations before constructing vectors. A valid 3DSX
        // may declare a very large BSS that is not represented in the file.
        constexpr std::uint64_t kGuestMemoryBudget = 16ULL * 1024ULL * 1024ULL;
        constexpr std::size_t kStackSize = 256U * 1024U;
        const auto alignGuestPage = [](std::uint64_t size) noexcept -> std::uint64_t {
            return (size + 0xFFFULL) & ~0xFFFULL;
        };
        const std::uint64_t requestedGuestMemory =
                alignGuestPage(info.codeSize) +
                alignGuestPage(info.readOnlySize) +
                alignGuestPage(static_cast<std::uint64_t>(info.dataSize) + info.bssSize) +
                static_cast<std::uint64_t>(kStackSize);
        if (requestedGuestMemory > kGuestMemoryBudget) {
            env->ReleaseByteArrayElements(fileBytes, raw, JNI_ABORT);
            bytesReleased = true;
            return env->NewStringUTF(
                    "Image 3DSX refusée : mémoire invitée supérieure à 16 Mio.");
        }
        std::vector<std::uint8_t> code(info.codeSize);
        std::vector<std::uint8_t> readOnly(info.readOnlySize);
        const std::uint64_t dataMemorySize =
                static_cast<std::uint64_t>(info.dataSize) + info.bssSize;
        if (dataMemorySize > static_cast<std::uint64_t>(SIZE_MAX)) {
            env->ReleaseByteArrayElements(fileBytes, raw, JNI_ABORT);
            bytesReleased = true;
            return env->NewStringUTF("Image 3DSX refusée : segment données/BSS trop grand.");
        }
        std::vector<std::uint8_t> data(static_cast<std::size_t>(dataMemorySize));
        std::vector<std::uint8_t> stackBytes(kStackSize, 0U);
        constexpr std::uint64_t kAddressLimit = 1ULL << 32U;
        std::uint64_t cursor = 0x00100000ULL;
        const auto& alignPage = alignGuestPage;
        const cyber3ds::ThreeDsxSegmentBases bases{
            static_cast<std::uint32_t>(cursor),
            static_cast<std::uint32_t>(cursor += alignPage(info.codeSize)),
            static_cast<std::uint32_t>(cursor += alignPage(info.readOnlySize))
        };
        cursor += alignPage(static_cast<std::uint64_t>(info.dataSize) + info.bssSize);
        if (cursor + kStackSize > kAddressLimit) {
            env->ReleaseByteArrayElements(fileBytes, raw, JNI_ABORT);
            bytesReleased = true;
            return env->NewStringUTF("Image 3DSX trop grande pour l’espace mémoire de test.");
        }
        const cyber3ds::ThreeDsxStack stack{
            stackBytes.data(), stackBytes.size(), static_cast<std::uint32_t>(cursor)};
        const cyber3ds::ThreeDsxSegmentBuffers buffers{
            code.data(), code.size(), readOnly.data(), readOnly.size(),
            data.data(), data.size()};
        cyber3ds::ThreeDsxRelocationDiagnostic relocationDiagnostic{};
        const auto prepared = cyber3ds::prepareThreeDsxImage(
                bytes, static_cast<std::size_t>(length), buffers, bases, info, &relocationDiagnostic);
        env->ReleaseByteArrayElements(fileBytes, raw, JNI_ABORT);
        bytesReleased = true;
        if (prepared.status != cyber3ds::ThreeDsxPrepareStatus::kReady) {
            const std::string message = "Préparation 3DSX refusée. Chargement="
                    + std::to_string(static_cast<unsigned int>(prepared.loadStatus))
                    + ", relocalisation="
                    + std::to_string(static_cast<unsigned int>(prepared.relocationStatus))
                    + " (" + relocationStatusName(prepared.relocationStatus) + ")"
                    + ", segment=" + std::to_string(relocationDiagnostic.segment)
                    + ", mot=" + std::to_string(relocationDiagnostic.word)
                    + ", valeur=" + std::to_string(relocationDiagnostic.raw)
                    + ", cible=" + std::to_string(relocationDiagnostic.imageOffset)
                    + ", fin image alignee=" + std::to_string(alignGuestPage(info.codeSize)\n                            + alignGuestPage(info.readOnlySize)\n                            + alignGuestPage(static_cast<std::uint64_t>(info.dataSize) + info.bssSize))\n                    + ", tailles=" + std::to_string(info.codeSize) + "/"
                    + std::to_string(info.readOnlySize) + "/"
                    + std::to_string(info.dataSize) + "/" + std::to_string(info.bssSize)
                    + ". Aucun code invité exécuté.";
            return env->NewStringUTF(message.c_str());
        }
        std::array<cyber3ds::ArmInterruptLines,
                cyber3ds::kArmMaximumInterruptRunCycles> quietSamples{};
        cyber3ds::ArmCpuState cpu{};
        cyber3ds::ArmExceptionContext exceptions{};
        // Per-run synthetic display surfaces. These are not a 3DS GPU.
        std::vector<std::uint8_t> topPixels(400U * 240U * 4U, 0U);
        std::vector<std::uint8_t> bottomPixels(320U * 240U * 4U, 0U);
        cyber3ds::Framebuffer top, bottom;
        if (!top.bind(topPixels.data(), topPixels.size(), 400U, 240U, 1600U) ||
            !bottom.bind(bottomPixels.data(), bottomPixels.size(), 320U, 240U, 1280U))
            return env->NewStringUTF("Surfaces prototype indisponibles.");
        cyber3ds::PrototypeDisplayService display{&top, &bottom};
        cyber3ds::PrototypeServiceBridge<4U, 64U> bridge;
        if (bridge.registry().registerService("disp:sim",
                &cyber3ds::PrototypeDisplayService::fill, &display) !=
                cyber3ds::ServiceDispatchStatus::kDispatched)
            return env->NewStringUTF("Enregistrement du service prototype impossible.");
        cyber3ds::GuestServiceAdapter<4U, 64U> adapter(bridge);
        const auto run = cyber3ds::runPrototypeThreeDsxWithServices(
                info, buffers, bases, &stack, 0U, cyber3ds::ArmInstructionSetState::kA32,
                cpu, exceptions, quietSamples.data(), quietSamples.size(),
                cyber3ds::kArmMaximumInterruptRunCycles, 0U, adapter);
        // Publish only a frame produced by a dispatched synthetic service.
        if (run.dispatchedServices != 0U) {
            std::vector<std::uint8_t> composed(400U * 480U * 4U);
            if (cyber3ds::composeDualScreens(topPixels.data(), topPixels.size(), 1600U,
                    bottomPixels.data(), bottomPixels.size(), 1280U,
                    composed.data(), composed.size(), 1600U)) {
                std::vector<jint> pixels(400U * 480U);
                for (std::size_t i = 0; i < pixels.size(); ++i) {
                    const auto* p = composed.data() + i * 4U;
                    pixels[i] = static_cast<jint>((std::uint32_t(p[3]) << 24U) |
                        (std::uint32_t(p[0]) << 16U) | (std::uint32_t(p[1]) << 8U) | p[2]);
                }
                std::lock_guard<std::mutex> lock(cyber3ds::gPrototypeFrameMutex);
                cyber3ds::gPrototypeFrame.swap(pixels);
            }
        }
        const char* outcome = run.status == cyber3ds::PrototypeServiceRunStatus::kProcessExited
                ? "SVC ExitProcess reçu"
                : run.status == cyber3ds::PrototypeServiceRunStatus::kUnhandledSvc
                ? "SVC non pris en charge : arrêt protégé"
                : run.status == cyber3ds::PrototypeServiceRunStatus::kBudgetReached
                ? "Budget de cycles atteint"
                : run.status == cyber3ds::PrototypeServiceRunStatus::kServiceRejected
                ? "Service prototype refusé"
                : "Arrêt protégé du prototype";
        const std::string message = std::string("Exécution ARM prototype terminée.\\n")
                + outcome + "\\nInstructions : " + std::to_string(run.executedInstructions)
                + "\\nCycles : " + std::to_string(run.completedCycles)
                + "\\nServices synthétiques : " + std::to_string(run.dispatchedServices)
                + "\\nPC : " + cyber3ds::formatGuestAddress(cpu.registers[cyber3ds::kArmProgramCounter])
                + "\\nAffichage synthétique disponible si le service a été appelé ; pas de GPU 3DS.";
        return env->NewStringUTF(message.c_str());
    } catch (const std::bad_alloc&) {
        if (!bytesReleased) env->ReleaseByteArrayElements(fileBytes, raw, JNI_ABORT);
        return env->NewStringUTF("Mémoire insuffisante pour préparer l’image 3DSX.");
    }
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativePrepareReadableCxi(JNIEnv* env, jobject,
        jbyteArray fileBytes) {
    if (fileBytes == nullptr) return env->NewStringUTF("Partition CXI absente.");
    const jsize length = env->GetArrayLength(fileBytes);
    if (length <= 0 || length > 32 * 1024 * 1024)
        return env->NewStringUTF("Taille CXI invalide : limite de 32 Mio.");
    try {
        std::vector<std::uint8_t> partitionBytes(static_cast<std::size_t>(length));
        env->GetByteArrayRegion(fileBytes, 0, length,
                reinterpret_cast<jbyte*>(partitionBytes.data()));
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            return env->NewStringUTF("Lecture de la partition CXI impossible.");
        }
        cyber3ds::MemoryByteSource source(partitionBytes.data(), partitionBytes.size());
        cyber3ds::BoundedReader partition(source, 0U, partitionBytes.size());
        cyber3ds::CxiExecutableViews executable{};
        const auto inspected = cyber3ds::inspectReadableCxiExecutable(partition, executable);
        if (inspected != cyber3ds::CxiExecutableStatus::kValid) {
            const std::string message = "CXI non lisible ou non valide (code "
                    + std::to_string(static_cast<unsigned int>(inspected))
                    + "). Cette étape ne déchiffre pas les partitions.";
            return env->NewStringUTF(message.c_str());
        }
        cyber3ds::CxiProcessImagePlan plan{};
        const auto planned = cyber3ds::planReadableCxiProcess(executable, plan);
        if (planned != cyber3ds::CxiProcessPlanStatus::kValid) {
            const std::string message = "Plan CXI refusé (code "
                    + std::to_string(static_cast<unsigned int>(planned)) + ").";
            return env->NewStringUTF(message.c_str());
        }
        constexpr std::uint64_t kGuestBudget = 16ULL * 1024ULL * 1024ULL;
        if (plan.totalReservedBytes > kGuestBudget ||
            plan.expandedCodeBytes > kGuestBudget ||
            plan.bssSizeBytes > kGuestBudget - plan.expandedCodeBytes)
            return env->NewStringUTF("CXI refusé : budget mémoire prototype de 16 Mio dépassé.");
        const std::size_t codeBytes = plan.expandedCodeBytes;
        const std::size_t stagedBytes = codeBytes + plan.bssSizeBytes;
        std::vector<std::uint8_t> scratch(codeBytes);
        std::vector<std::uint8_t> staged(stagedBytes);
        cyber3ds::CxiPreparationResult prepared{};
        const auto status = cyber3ds::prepareReadableCxiImage(
                partition, scratch.data(), scratch.size(), staged.data(),
                staged.size(), prepared);
        if (status != cyber3ds::CxiPreparationStatus::kPrepared) {
            const std::string message = "Préparation CXI refusée (code "
                    + std::to_string(static_cast<unsigned int>(status)) + ").";
            return env->NewStringUTF(message.c_str());
        }
        // Execute a bounded series of short ARM11 slices. A guest that
        // reaches the slice budget may continue, but SVCs and faults stop
        // immediately; the total instruction budget is never unbounded.
        constexpr std::uint32_t kCxiSliceCycles = 64U;
        constexpr std::uint32_t kCxiMaximumSlices = 16U;
        constexpr std::uint32_t kCxiStackBase = 0xE0000000U;
        std::vector<std::uint8_t> guestStack(prepared.plan.stackSizeBytes, 0U);
        cyber3ds::CxiArmMemoryView memory(prepared.image, staged.data(),
                staged.size(), guestStack.data(), guestStack.size(), kCxiStackBase);
        if (!memory.valid()) {
            return env->NewStringUTF(
                    "CXI préparée, mais la vue mémoire ARM11 a été refusée.");
        }
        cyber3ds::CxiArmProcessContext context{};
        const auto contextStatus = cyber3ds::initializeCxiArmProcessContext(
                prepared.image, memory, prepared.image.segments[0].virtualAddress,
                cyber3ds::ArmInstructionSetState::kA32, context);
        if (contextStatus != cyber3ds::CxiArmProcessContextStatus::kReady) {
            return env->NewStringUTF(
                    "CXI préparée, mais l'initialisation du contexte ARM11 a échoué.");
        }
        cyber3ds::CxiProcessControlBlock process{};
        if (cyber3ds::adoptCxiProcessContext(context, process) !=
                    cyber3ds::CxiProcessLifecycleResult::kOk ||
            cyber3ds::startCxiProcess(process) !=
                    cyber3ds::CxiProcessLifecycleResult::kOk) {
            return env->NewStringUTF(
                    "CXI préparée, mais le démarrage du contexte invité a échoué.");
        }
        std::array<cyber3ds::ArmInterruptLines, kCxiSliceCycles> quietLines{};
        cyber3ds::ArmExceptionContext exceptions{};
        cyber3ds::CxiProcessStepResult run{};
        for (std::uint32_t slice = 0U; slice < kCxiMaximumSlices; ++slice) {
            run = cyber3ds::stepCxiProcess(process, memory, exceptions,
                    quietLines.data(), quietLines.size(), kCxiSliceCycles, 0U,
                    nullptr, nullptr);
            if (run.run.status != cyber3ds::CxiProcessRunStatus::kBudgetReached)
                break;
        }
        std::string executionReport;
        if (run.run.status == cyber3ds::CxiProcessRunStatus::kBudgetReached) {
            executionReport = "ARM11 : budget borné atteint après "
                    + std::to_string(process.lifecycle.completedCycles)
                    + " cycles (maximum 1024).";
        } else if (run.run.status == cyber3ds::CxiProcessRunStatus::kYieldedForSvc) {
            executionReport = run.dispatch == cyber3ds::CxiSvcDispatchStatus::kOk
                    ? "ARM11 : service de sortie traité dans le prototype."
                    : "ARM11 : arrêt sûr sur un service 3DS non pris en charge.";
        } else {
            executionReport = "ARM11 : exécution arrêtée de façon sûre (état "
                    + std::to_string(static_cast<unsigned int>(run.run.status)) + ").";
        }
        const std::string message =
                "Partition CXI lisible préparée avec succès.\n"
                "Code décompressé : " + std::to_string(prepared.image.codeBytes)
                + " octets\nBSS initialisé : "
                + std::to_string(prepared.image.bssBytes)
                + " octets\nSegments validés : 3\n"
                + executionReport + "\n"
                  "Prototype limité : pas de noyau, services 3DS complets, "
                  "déchiffrement ni rendu de jeu.";
        return env->NewStringUTF(message.c_str());
    } catch (const std::bad_alloc&) {
        return env->NewStringUTF("Mémoire insuffisante pour préparer cette partition CXI.");
    }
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

extern "C" JNIEXPORT jboolean JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeStartAudioTestTone(JNIEnv*, jobject) {
    constexpr std::size_t sampleRate = 44100U;
    constexpr std::size_t sampleCount = sampleRate / 2U;
    constexpr double pi = 3.14159265358979323846;
    std::int16_t samples[sampleCount];
    for (std::size_t i = 0U; i < sampleCount; ++i) {
        const double envelope = i < 220U
                ? static_cast<double>(i) / 220.0
                : (i >= sampleCount - 220U
                    ? static_cast<double>(sampleCount - i) / 220.0 : 1.0);
        const double wave = std::sin(2.0 * pi * 440.0 *
                static_cast<double>(i) / static_cast<double>(sampleRate));
        samples[i] = static_cast<std::int16_t>(wave * envelope * 5000.0);
    }
    std::lock_guard<std::mutex> lock(cyber3ds::gAudioMutex);
    cyber3ds::gAudioQueue.clear();
    return cyber3ds::gAudioQueue.push(samples, sampleCount) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeReadAudio(JNIEnv* env, jobject,
        jshortArray output) {
    if (output == nullptr) return 0;
    const jsize length = env->GetArrayLength(output);
    if (length <= 0) return 0;
    jshort* samples = env->GetShortArrayElements(output, nullptr);
    if (samples == nullptr) return 0;
    std::size_t copied = 0U;
    {
        std::lock_guard<std::mutex> lock(cyber3ds::gAudioMutex);
        copied = std::min<std::size_t>(static_cast<std::size_t>(length),
                cyber3ds::gAudioQueue.queuedFrames());
        if (copied > 0U) cyber3ds::gAudioQueue.pop(samples, copied);
    }
    if (copied < static_cast<std::size_t>(length)) {
        std::fill(samples + copied, samples + length, static_cast<jshort>(0));
    }
    env->ReleaseShortArrayElements(output, samples, 0);
    return static_cast<jint>(copied);
}

extern "C" JNIEXPORT jintArray JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativePrototypeFrame(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(cyber3ds::gPrototypeFrameMutex);
    if (cyber3ds::gPrototypeFrame.size() != 400U * 480U) return nullptr;
    jintArray result = env->NewIntArray(static_cast<jsize>(cyber3ds::gPrototypeFrame.size()));
    if (result) env->SetIntArrayRegion(result, 0,
            static_cast<jsize>(cyber3ds::gPrototypeFrame.size()), cyber3ds::gPrototypeFrame.data());
    return result;
}

#include "dual_cpu_execution.h"

// Bounded synthetic diagnostic only; no guest files or hardware emulation.
extern "C" JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeTestDualCpu(JNIEnv* env, jobject) {
    using namespace cyber3ds;
    std::array<std::uint8_t, 128> a{}, b{};
    ArmMemoryBus bus9(a.data(), a.size()), bus11(b.data(), b.size());
    // Prototype shared RAM: both bus views refer to the same backing storage.
    // This is not a retail 3DS address map.
    std::array<std::uint8_t, 64> shared{};
    constexpr std::uint32_t sharedBase = 0x1000U;
    std::uint32_t observed = 0U;
    if (!bus9.mapBank(shared.data(), shared.size(), sharedBase, true, false) ||
        !bus11.mapBank(shared.data(), shared.size(), sharedBase, true, false) ||
        !bus9.write32(sharedBase, 0x12345678U) ||
        !bus11.read32(sharedBase, observed) || observed != 0x12345678U ||
        !bus11.write32(sharedBase + 4U, 0xABCDEF01U) ||
        !bus9.read32(sharedBase + 4U, observed) || observed != 0xABCDEF01U)
        return env->NewStringUTF("Double CPU : test de memoire partagee echoue.");
    CpuModule m9, m11;
    DualCpuState state{};
    state.arm9.cpsr = 0x1FU;
    state.arm11.cpsr = 0x1FU;
    state.arm9.registers[1] = 10U;
    state.arm9.registers[2] = 2U;
    state.arm11.registers[1] = 20U;
    state.arm11.registers[2] = 3U;
    if (!m9.initialize({CpuTarget::kArm9}) || !m11.initialize({CpuTarget::kArm11}) ||
        !bus9.write32(0U, 0xE0810002U) || !bus11.write32(0U, 0xE0810002U))
        return env->NewStringUTF("Diagnostic double CPU : initialisation impossible.");
    const std::array<ArmInterruptLines, 1> quiet{};
    const DualCpuInterruptInputs inputs{quiet.data(), 1U, quiet.data(), 1U, 0U, 0U};
    DualCpuExecution runner(1U);
    // A missing sample must not advance either CPU or lose the first slice.
    const DualCpuInterruptInputs missing{nullptr, 0U, quiet.data(), 1U, 0U, 0U};
    const auto rejected = runner.run(state, m9, m11, bus9, bus11, missing, 1U);
    const bool retrySafe = rejected.stopped && rejected.slicesCompleted == 0U &&
        rejected.arm9Cycles == 0U && rejected.arm11Cycles == 0U &&
        state.arm9.registers[0] == 0U && state.arm11.registers[0] == 0U;
    const auto result = runner.run(state, m9, m11, bus9, bus11, inputs, 2U);
    const bool ok = retrySafe && !result.stopped && result.slicesCompleted == 2U &&
        result.arm9Cycles == 1U && result.arm11Cycles == 1U &&
        state.arm9.registers[0] == 12U && state.arm11.registers[0] == 23U;
    // Execute a guest STR on ARM9, then a guest LDR on ARM11.
    // Both instructions address the same shared, non-executable RAM bank.
    runner.reset();
    DualCpuState exchange{};
    exchange.arm9.cpsr = exchange.arm11.cpsr = 0x1FU;
    exchange.arm9.registers[1] = 0x31415926U;
    exchange.arm9.registers[3] = sharedBase;
    exchange.arm11.registers[3] = sharedBase;
    const bool programsReady = bus9.write32(0U, 0xE5831000U) &&
                               bus11.write32(0U, 0xE5930000U);
    bool exchangeOk = false;
    if (programsReady) {
        const auto exchangeRun = runner.run(exchange, m9, m11, bus9, bus11, inputs, 2U);
        exchangeOk = !exchangeRun.stopped && exchangeRun.slicesCompleted == 2U &&
            exchangeRun.arm9Cycles == 1U && exchangeRun.arm11Cycles == 1U &&
            exchange.arm11.registers[0] == 0x31415926U;
        // Reverse direction on the next two scheduled slices. The ARM11
        // stores at sharedBase+4; ARM9 reads it on its following slice.
        exchange.arm11.registers[1] = 0x27182818U;
        const bool reverseReady = bus11.write32(4U, 0xE5831004U) &&
                                  bus9.write32(4U, 0xE1A00000U) &&
                                  bus9.write32(8U, 0xE5930004U);
        if (exchangeOk && reverseReady) {
            const auto store = runner.run(exchange, m9, m11, bus9, bus11, inputs, 2U);
            const auto load = runner.run(exchange, m9, m11, bus9, bus11, inputs, 1U);
            exchangeOk = !store.stopped && !load.stopped &&
                store.slicesCompleted == 2U && load.slicesCompleted == 1U &&
                exchange.arm9.registers[0] == 0x27182818U;
        } else {
            exchangeOk = false;
        }
    }
    return env->NewStringUTF(ok && exchangeOk
        ? "Double CPU : test synthetique reussi (ARM9, ARM11, reprise et echange memoire)."
        : "Double CPU : test synthetique echoue.");
}
