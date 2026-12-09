#include "jni_bridge.hpp"

#include <Geode/Geode.hpp>
#include <Geode/cocos/platform/android/jni/JniHelper.h>
#include <jni.h>
#include <time.h>
#include <sys/stat.h>
#include <cstdio>
#include <string>

using namespace geode::prelude;

namespace cbf {
namespace {
    void (*g_sink)(const TouchEvent&) = nullptr;
    int g_fingers = 0; // solo se toca desde el hilo de UI

    // (I)(J)V  ->  action, eventTime en ms
    void JNICALL nativeOnTouch(JNIEnv*, jclass, jint action, jlong eventTimeMs) {
        if (!g_sink) return;
        int64_t t = int64_t(eventTimeMs) * 1000000LL;

        switch (action) {
            case 0: // ACTION_DOWN: primer dedo
                g_fingers = 1;
                g_sink({t, true});
                break;
            case 5: // POINTER_DOWN: dedos extra, no es un clic nuevo
                g_fingers++;
                break;
            case 6: // POINTER_UP
                if (g_fingers > 1) g_fingers--;
                break;
            case 1: // UP
            case 3: // CANCEL
                if (g_fingers > 0) {
                    g_fingers = 0;
                    g_sink({t, false});
                }
                break;
        }
    }

    jstring jstr(JNIEnv* env, const std::string& s) { return env->NewStringUTF(s.c_str()); }

    bool copyFile(const std::string& from, const std::string& to) {
        chmod(to.c_str(), 0644);   // por si quedó solo-lectura de una ejecución anterior
        remove(to.c_str());
        FILE* in = fopen(from.c_str(), "rb");
        if (!in) return false;
        FILE* out = fopen(to.c_str(), "wb");
        if (!out) { fclose(in); return false; }
        char buf[8192];
        size_t n;
        bool ok = true;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0) {
            if (fwrite(buf, 1, n, out) != n) { ok = false; break; }
        }
        fclose(in);
        if (fclose(out) != 0) ok = false;
        return ok;
    }
}

int64_t monotonicNs() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts); // igual en armeabi-v7a y arm64-v8a
    return int64_t(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
}

void setTouchSink(void (*sink)(const TouchEvent&)) { g_sink = sink; }

bool installTouchBridge() {
    JNIEnv* env = JniHelper::getEnv();
    if (!env) { log::error("CBF: sin JNIEnv"); return false; }

    // 1. Copiar el dex a una ruta propia y dejarlo solo-lectura (obligatorio en Android 14+).
    //    Geode 6 cambió std::filesystem por asp::fs, así que trabajamos con strings + POSIX.
    std::string src = geode::utils::string::pathToString(Mod::get()->getResourcesDir() / "cbf.dex");
    std::string dir = geode::utils::string::pathToString(Mod::get()->getSaveDir());
    std::string dst = dir + "/cbf.dex";
    std::string opt = dir + "/odex";
    mkdir(dir.c_str(), 0755);
    mkdir(opt.c_str(), 0755);
    if (!copyFile(src, dst)) { log::error("CBF: no pude copiar el dex ({} -> {})", src, dst); return false; }
    chmod(dst.c_str(), 0444);

    // 2. Obtener la Activity (Cocos2dxActivity.getContext()).
    JniMethodInfo mi;
    if (!JniHelper::getStaticMethodInfo(mi, "org/cocos2dx/lib/Cocos2dxActivity",
                                        "getContext", "()Landroid/content/Context;")) {
        log::error("CBF: no encontré Cocos2dxActivity.getContext");
        return false;
    }
    jobject activity = mi.env->CallStaticObjectMethod(mi.classID, mi.methodID);
    if (!activity) { log::error("CBF: Activity nula"); return false; }

    // 3. DexClassLoader con el classloader de la app como padre.
    jclass actCls = env->GetObjectClass(activity);
    jmethodID getCL = env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject parent = env->CallObjectMethod(activity, getCL);

    jclass dclCls = env->FindClass("dalvik/system/DexClassLoader");
    jmethodID dclCtor = env->GetMethodID(dclCls, "<init>",
        "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/ClassLoader;)V");
    jobject dcl = env->NewObject(dclCls, dclCtor,
        jstr(env, dst), jstr(env, opt), (jstring)nullptr, parent);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); return false; }

    // 4. Cargar la clase y registrar el nativo.
    jmethodID loadClass = env->GetMethodID(dclCls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jclass cls = (jclass)env->CallObjectMethod(dcl, loadClass, jstr(env, "cbf.CBFTouch"));
    if (env->ExceptionCheck() || !cls) { env->ExceptionDescribe(); env->ExceptionClear(); return false; }

    JNINativeMethod methods[] = {
        {"nativeOnTouch", "(IJ)V", (void*)nativeOnTouch},
    };
    if (env->RegisterNatives(cls, methods, 1) != 0) { log::error("CBF: RegisterNatives falló"); return false; }

    // 5. Instalar el listener en el hilo de UI.
    jmethodID install = env->GetStaticMethodID(cls, "install", "(Landroid/app/Activity;)V");
    env->CallStaticVoidMethod(cls, install, activity);
    if (env->ExceptionCheck()) { env->ExceptionDescribe(); env->ExceptionClear(); return false; }

    log::info("CBF: puente táctil instalado");
    return true;
}
} // namespace cbf
