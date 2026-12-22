#include <jni.h>
#include "diag.h"

extern "C" JNIEXPORT jstring JNICALL
Java_com_xboxdroid_MainActivity_runDiagnostics(JNIEnv* env, jclass) {
    return env->NewStringUTF(BuildDiagnosticsReport().c_str());
}
