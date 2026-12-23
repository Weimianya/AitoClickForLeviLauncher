#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include <jni.h>

namespace autoclick {

// Loads the tiny AttackBridge DEX from memory with InMemoryDexClassLoader and
// calls through JNI. This avoids Android's writable-DEX-file rejection on
// LeviLauncher's shared-media mod data directory.
class AttackBridge {
public:
    AttackBridge() = default;
    AttackBridge(const AttackBridge &) = delete;
    AttackBridge &operator=(const AttackBridge &) = delete;
    ~AttackBridge();

    bool initialize(JavaVM *vm, const std::filesystem::path &packagedDex,
                    const std::filesystem::path &dataDir, std::string &error);

    void shutdown();

    [[nodiscard]] bool isReady() const noexcept {
        return m_vm != nullptr && m_bridgeClass != nullptr && m_activityStateClass != nullptr &&
               m_postAttack != nullptr && m_getCurrentActivity != nullptr;
    }

    // Schedules one press/release pair. secondary=false is left-click/attack
    // (gamepad R2 or Pojav mouse primary); secondary=true is right-click/use
    // (gamepad L2 or Pojav mouse secondary). May be called from the click
    // worker thread. Returns false with a diagnostic when no Activity is
    // available.
    bool postAttack(int holdMs, bool useMouseInput, bool secondary, std::string &error);
    // Starts/stops the pulse animation of one external button. Best effort.
    void setButtonRunning(const char *buttonId, bool running);
    // Asks the Java bridge to (re)apply the two-line labels to the current
    // overlay views. Safe to call repeatedly; retries while views are created.
    void prepareButtons();

private:
    JavaVM *m_vm{};
    jobject m_dexLoader{};
    // Backing storage for the direct ByteBuffer handed to
    // InMemoryDexClassLoader. It must outlive the class loader.
    std::vector<std::uint8_t> m_bridgeDex;
    jclass m_bridgeClass{};
    jclass m_activityStateClass{};
    jmethodID m_postAttack{};
    jmethodID m_setButtonRunning{};
    jmethodID m_prepareButtonLabels{};
    jmethodID m_getCurrentActivity{};
};

} // namespace autoclick
