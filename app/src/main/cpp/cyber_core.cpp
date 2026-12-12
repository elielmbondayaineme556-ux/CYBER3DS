#include <jni.h>

namespace {
constexpr char kEngineVersion[] = "0.5.0-dev";
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_nexora_cyber3ds_MainActivity_nativeGetEngineVersion(JNIEnv* env, jobject /* thiz */) {
    return env->NewStringUTF(kEngineVersion);
}
