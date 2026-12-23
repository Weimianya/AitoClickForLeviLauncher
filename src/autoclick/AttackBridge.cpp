#include "autoclick/AttackBridge.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>
#include <vector>

#include <sys/stat.h>

#include <pl/Logger.hpp>

namespace autoclick {
namespace {

JNIEnv *getEnv(JavaVM *vm, bool &attached) {
    attached = false;
    if (!vm) {
        return nullptr;
    }

    JNIEnv *env = nullptr;
    const jint status = vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
            return nullptr;
        }
        attached = true;
    } else if (status != JNI_OK) {
        return nullptr;
    }
    return env;
}

void releaseEnv(JavaVM *vm, bool attached) {
    if (vm && attached) {
        vm->DetachCurrentThread();
    }
}

std::string takeJavaException(JNIEnv *env, const char *where) {
    if (!env || !env->ExceptionCheck()) {
        return {};
    }

    jthrowable throwable = env->ExceptionOccurred();
    env->ExceptionClear();

    std::string detail = "unknown Java exception";
    if (throwable) {
        jclass throwableClass = env->FindClass("java/lang/Throwable");
        if (throwableClass) {
            jmethodID toString = env->GetMethodID(throwableClass, "toString",
                                                  "()Ljava/lang/String;");
            if (toString) {
                jstring text = static_cast<jstring>(
                        env->CallObjectMethod(throwable, toString));
                if (env->ExceptionCheck()) {
                    env->ExceptionClear();
                } else if (text) {
                    const char *chars = env->GetStringUTFChars(text, nullptr);
                    if (chars) {
                        detail = chars;
                        env->ReleaseStringUTFChars(text, chars);
                    }
                    env->DeleteLocalRef(text);
                }
            }
            env->DeleteLocalRef(throwableClass);
        }
        env->DeleteLocalRef(throwable);
    }
    return std::string(where) + ": " + detail;
}

std::string exceptionOr(JNIEnv *env, const char *where, std::string fallback) {
    std::string exception = takeJavaException(env, where);
    return exception.empty() ? std::move(fallback) : exception;
}

} // namespace

AttackBridge::~AttackBridge() {
    shutdown();
}

bool AttackBridge::initialize(JavaVM *vm, const std::filesystem::path &packagedDex,
                             const std::filesystem::path &dataDir, std::string &error) {
    shutdown();
    error.clear();

    if (!vm) {
        error = "JavaVM is unavailable";
        return false;
    }
    if (packagedDex.empty() || !std::filesystem::is_regular_file(packagedDex)) {
        error = "bundled bridge DEX is missing: " + packagedDex.string();
        return false;
    }

    // LeviLauncher puts the mod data directory on shared media
    // (/storage/emulated/0/Android/media/...). Android rejects a DEX from
    // there as a "Writable dex file ... is not allowed", even after chmod.
    // Load the DEX from a direct ByteBuffer with InMemoryDexClassLoader
    // instead; no writable code file is involved.
    {
        std::ifstream input(packagedDex, std::ios::binary | std::ios::ate);
        if (!input) {
            error = "cannot open bundled bridge DEX: " + packagedDex.string();
            return false;
        }
        const std::streampos end = input.tellg();
        if (end <= 0) {
            error = "bundled bridge DEX is empty: " + packagedDex.string();
            return false;
        }
        const auto size = static_cast<std::size_t>(end);
        m_bridgeDex.resize(size);
        input.seekg(0, std::ios::beg);
        if (!input.read(reinterpret_cast<char *>(m_bridgeDex.data()),
                        static_cast<std::streamsize>(size)) ||
            static_cast<std::size_t>(input.gcount()) != size) {
            m_bridgeDex.clear();
            error = "cannot read bundled bridge DEX: " + packagedDex.string();
            return false;
        }
    }

    // Remove the old on-disk staging copies from earlier releases. They are
    // not used anymore because the DEX is loaded directly from memory.
    std::error_code cleanupError;
    std::filesystem::remove(dataDir / "attack_bridge.dex", cleanupError);
    cleanupError.clear();
    std::filesystem::remove_all(dataDir / "dex", cleanupError);

    bool attached = false;
    JNIEnv *env = getEnv(vm, attached);
    if (!env) {
        error = "cannot attach the current thread to the JVM";
        return false;
    }

    bool success = false;
    if (env->PushLocalFrame(48) < 0) {
        error = exceptionOr(env, "PushLocalFrame", "JNI local frame allocation failed");
        releaseEnv(vm, attached);
        return false;
    }

    do {
        jclass threadClass = env->FindClass("java/lang/Thread");
        if (!threadClass) {
            error = exceptionOr(env, "FindClass(Thread)", "Thread class not found");
            break;
        }
        jmethodID currentThreadMethod = env->GetStaticMethodID(
                threadClass, "currentThread", "()Ljava/lang/Thread;");
        if (!currentThreadMethod) {
            error = exceptionOr(env, "Thread.currentThread", "missing currentThread");
            break;
        }
        jobject currentThread = env->CallStaticObjectMethod(threadClass, currentThreadMethod);
        jmethodID getContextClassLoader = env->GetMethodID(
                threadClass, "getContextClassLoader", "()Ljava/lang/ClassLoader;");
        if (!getContextClassLoader) {
            error = exceptionOr(env, "Thread.getContextClassLoader", "missing class loader accessor");
            break;
        }
        jobject classLoader = env->CallObjectMethod(currentThread, getContextClassLoader);
        if (!classLoader) {
            // Fall back to the system class loader. On Android this is normally
            // the application PathClassLoader.
            jclass classLoaderClass = env->FindClass("java/lang/ClassLoader");
            if (classLoaderClass) {
                jmethodID getSystemClassLoader = env->GetStaticMethodID(
                        classLoaderClass, "getSystemClassLoader", "()Ljava/lang/ClassLoader;");
                if (getSystemClassLoader) {
                    classLoader = env->CallStaticObjectMethod(
                            classLoaderClass, getSystemClassLoader);
                }
            }
        }
        if (!classLoader) {
            error = exceptionOr(env, "get application class loader",
                                "application class loader is unavailable");
            break;
        }

        jclass classLoaderClass = env->FindClass("java/lang/ClassLoader");
        if (!classLoaderClass) {
            error = exceptionOr(env, "FindClass(ClassLoader)", "ClassLoader class not found");
            break;
        }
        jmethodID loadClass = env->GetMethodID(classLoaderClass, "loadClass",
                                               "(Ljava/lang/String;)Ljava/lang/Class;");
        if (!loadClass) {
            error = exceptionOr(env, "ClassLoader.loadClass", "missing loadClass");
            break;
        }

        jstring stateName = env->NewStringUTF(
                "org.levimc.launcher.core.minecraft.MinecraftActivityState");
        jclass stateClass = static_cast<jclass>(
                env->CallObjectMethod(classLoader, loadClass, stateName));
        if (!stateClass) {
            error = exceptionOr(env, "load MinecraftActivityState",
                                "this LeviLauncher build does not expose MinecraftActivityState");
            break;
        }
        jmethodID getCurrentActivity = env->GetStaticMethodID(
                stateClass, "getCurrentActivity", "()Landroid/app/Activity;");
        if (!getCurrentActivity) {
            error = exceptionOr(env, "MinecraftActivityState.getCurrentActivity",
                                "missing getCurrentActivity");
            break;
        }

        jclass inMemoryLoaderClass = env->FindClass(
                "dalvik/system/InMemoryDexClassLoader");
        if (!inMemoryLoaderClass) {
            error = exceptionOr(env, "FindClass(InMemoryDexClassLoader)",
                                "InMemoryDexClassLoader class not found");
            break;
        }
        jmethodID inMemoryConstructor = env->GetMethodID(
                inMemoryLoaderClass, "<init>",
                "(Ljava/nio/ByteBuffer;Ljava/lang/ClassLoader;)V");
        if (!inMemoryConstructor) {
            error = exceptionOr(env, "InMemoryDexClassLoader.<init>",
                                "missing InMemoryDexClassLoader constructor");
            break;
        }

        jobject dexBuffer = env->NewDirectByteBuffer(
                m_bridgeDex.data(), static_cast<jlong>(m_bridgeDex.size()));
        if (!dexBuffer) {
            error = exceptionOr(env, "NewDirectByteBuffer",
                                "cannot create bridge DEX ByteBuffer");
            break;
        }
        jobject dexLoader = env->NewObject(
                inMemoryLoaderClass, inMemoryConstructor, dexBuffer, classLoader);
        if (!dexLoader) {
            error = exceptionOr(env, "create InMemoryDexClassLoader",
                                "cannot create InMemoryDexClassLoader for the bridge");
            break;
        }

        jclass dexLoaderObjectClass = env->GetObjectClass(dexLoader);
        jmethodID dexLoadClass = env->GetMethodID(
                dexLoaderObjectClass, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
        if (!dexLoadClass) {
            error = exceptionOr(env, "DexClassLoader.loadClass", "missing DexClassLoader.loadClass");
            break;
        }
        jstring bridgeName = env->NewStringUTF("org.autoclick.AttackBridge");
        jclass bridgeClass = static_cast<jclass>(
                env->CallObjectMethod(dexLoader, dexLoadClass, bridgeName));
        if (!bridgeClass) {
            error = exceptionOr(env, "load AttackBridge", "AttackBridge class could not be loaded");
            break;
        }
        jmethodID postAttack = env->GetStaticMethodID(
                bridgeClass, "postAttack", "(Landroid/app/Activity;IZZ)V");
        if (!postAttack) {
            error = exceptionOr(env, "AttackBridge.postAttack",
                                "AttackBridge.postAttack signature mismatch");
            break;
        }
        jmethodID setButtonRunning = env->GetStaticMethodID(
                bridgeClass, "setButtonRunning", "(Ljava/lang/String;Z)V");
        if (!setButtonRunning) {
            error = exceptionOr(env, "AttackBridge.setButtonRunning",
                                "AttackBridge.setButtonRunning signature mismatch");
            break;
        }
        jmethodID prepareButtonLabels = env->GetStaticMethodID(
                bridgeClass, "prepareButtonLabels", "()V");
        if (!prepareButtonLabels) {
            error = exceptionOr(env, "AttackBridge.prepareButtonLabels",
                                "AttackBridge.prepareButtonLabels signature mismatch");
            break;
        }
        jobject globalLoader = env->NewGlobalRef(dexLoader);
        jclass globalBridge = static_cast<jclass>(env->NewGlobalRef(bridgeClass));
        jclass globalState = static_cast<jclass>(env->NewGlobalRef(stateClass));
        if (!globalLoader || !globalBridge || !globalState) {
            error = exceptionOr(env, "NewGlobalRef", "failed to retain JNI global references");
            if (globalLoader) env->DeleteGlobalRef(globalLoader);
            if (globalBridge) env->DeleteGlobalRef(globalBridge);
            if (globalState) env->DeleteGlobalRef(globalState);
            break;
        }

        m_dexLoader = globalLoader;
        m_bridgeClass = globalBridge;
        m_activityStateClass = globalState;
        m_postAttack = postAttack;
        m_setButtonRunning = setButtonRunning;
        m_prepareButtonLabels = prepareButtonLabels;
        m_getCurrentActivity = getCurrentActivity;
        m_vm = vm;
        success = true;
    } while (false);

    env->PopLocalFrame(nullptr);
    releaseEnv(vm, attached);
    if (!success) {
        shutdown();
    }
    return success;
}

void AttackBridge::shutdown() {
    if (!m_vm) {
        m_dexLoader = nullptr;
        m_bridgeClass = nullptr;
        m_activityStateClass = nullptr;
        m_postAttack = nullptr;
        m_setButtonRunning = nullptr;
        m_prepareButtonLabels = nullptr;
        m_getCurrentActivity = nullptr;
        m_bridgeDex.clear();
        return;
    }

    bool attached = false;
    JNIEnv *env = getEnv(m_vm, attached);
    if (env) {
        if (m_bridgeClass) env->DeleteGlobalRef(m_bridgeClass);
        if (m_activityStateClass) env->DeleteGlobalRef(m_activityStateClass);
        if (m_dexLoader) env->DeleteGlobalRef(m_dexLoader);
    }
    releaseEnv(m_vm, attached);

    m_vm = nullptr;
    m_dexLoader = nullptr;
    m_bridgeClass = nullptr;
    m_activityStateClass = nullptr;
    m_postAttack = nullptr;
    m_setButtonRunning = nullptr;
    m_prepareButtonLabels = nullptr;
    m_getCurrentActivity = nullptr;
    m_bridgeDex.clear();
}

bool AttackBridge::postAttack(int holdMs, bool useMouseInput, bool secondary,
                              std::string &error) {
    error.clear();
    if (!isReady()) {
        error = "autoclick input bridge is not initialized";
        return false;
    }

    bool attached = false;
    JNIEnv *env = getEnv(m_vm, attached);
    if (!env) {
        error = "attack worker cannot attach to the JVM";
        return false;
    }
    if (env->PushLocalFrame(16) < 0) {
        error = exceptionOr(env, "PushLocalFrame", "JNI local frame allocation failed");
        releaseEnv(m_vm, attached);
        return false;
    }

    bool success = false;
    jobject activity = env->CallStaticObjectMethod(m_activityStateClass, m_getCurrentActivity);
    if (env->ExceptionCheck()) {
        error = takeJavaException(env, "MinecraftActivityState.getCurrentActivity");
    } else if (!activity) {
        error = "game Activity is not ready yet";
    } else {
        env->CallStaticVoidMethod(m_bridgeClass, m_postAttack, activity,
                                  static_cast<jint>(std::clamp(holdMs, 1, 100)),
                                  useMouseInput ? JNI_TRUE : JNI_FALSE,
                                  secondary ? JNI_TRUE : JNI_FALSE);
        if (env->ExceptionCheck()) {
            error = takeJavaException(env, "AttackBridge.postAttack");
        } else {
            success = true;
        }
    }

    env->PopLocalFrame(nullptr);
    releaseEnv(m_vm, attached);
    return success;
}

void AttackBridge::setButtonRunning(const char *buttonId, bool running) {
    if (!isReady() || !m_setButtonRunning || !buttonId) {
        return;
    }
    bool attached = false;
    JNIEnv *env = getEnv(m_vm, attached);
    if (!env) {
        return;
    }
    jstring id = env->NewStringUTF(buttonId);
    if (id) {
        env->CallStaticVoidMethod(m_bridgeClass, m_setButtonRunning, id,
                                  running ? JNI_TRUE : JNI_FALSE);
        env->DeleteLocalRef(id);
    }
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }
    releaseEnv(m_vm, attached);
}

void AttackBridge::prepareButtons() {
    if (!isReady() || !m_prepareButtonLabels) {
        return;
    }
    bool attached = false;
    JNIEnv *env = getEnv(m_vm, attached);
    if (!env) {
        return;
    }
    env->CallStaticVoidMethod(m_bridgeClass, m_prepareButtonLabels);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }
    releaseEnv(m_vm, attached);
}

} // namespace autoclick
