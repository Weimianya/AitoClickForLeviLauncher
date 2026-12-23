#pragma once

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>
#include <thread>

#include <pl/Mod.hpp>
#include <pl/ModMenu.hpp>

#include "autoclick/AttackBridge.hpp"
#include "autoclick/Config.hpp"

namespace autoclick {

class AutoclickMod {
public:
    static AutoclickMod &instance();

    AutoclickMod();
    AutoclickMod(const AutoclickMod &) = delete;
    AutoclickMod &operator=(const AutoclickMod &) = delete;
    ~AutoclickMod();

    [[nodiscard]] ll::mod::NativeMod &getSelf() const noexcept { return mSelf; }

    bool load();
    bool enable();
    bool disable();
    bool unload();

private:
    static constexpr const char *LeftModuleId = "autoclick.automatic_attack";
    static constexpr const char *RightModuleId = "autoclick.automatic_use";
    static constexpr const char *ButtonId = "autoclick.floating_button";
    static constexpr const char *RightButtonId = "autoclick.right_button";
    static constexpr int kAttackHoldMs = 20;

    void onModuleToggle(std::string_view moduleId, bool enabled);
    void onConfigChanged(std::string_view moduleId, std::string_view key,
                         std::string_view value);
    void onButtonEvent(std::string_view buttonId, pl::modmenu::ButtonEvent event, float value);

    void startContinuous();
    void stopContinuous();
    void startRightContinuous();
    void stopRightContinuous();
    void stopWorker();
    void workerLoop();
    void performAttackOnce();
    void performRightClickOnce();
    bool registerFloatingButton(const char *moduleId, const char *buttonId,
                                const char *displayName, const char *label,
                                std::span<const unsigned char> icon);
    void updateHud();
    bool saveCurrentConfig(std::string_view reason);

    ll::mod::NativeMod &mSelf;
    std::optional<pl::config::ConfigFile<ModConfig>> mConfig;
    AttackBridge mAttackBridge;

    std::thread mWorker;
    std::mutex mWorkerMutex;
    std::condition_variable mWorkerCv;
    std::atomic<bool> mStopping{false};
    std::atomic<bool> mWakeWorker{false};
    std::atomic<bool> mLeftEnabled{false};
    std::atomic<bool> mRightEnabled{false};
    std::atomic<bool> mRunning{false};
    std::atomic<bool> mRightRunning{false};
    std::atomic<int> mCps{kDefaultCps};
    std::atomic<bool> mContinuousLeft{true};
    std::atomic<bool> mContinuousRight{true};
    std::atomic<bool> mUseMouseInput{false};
    std::atomic<int> mHudX{24};
    std::atomic<int> mHudY{44};
    std::atomic<int> mHudScale{100};
    std::atomic<bool> mLastAttackFailed{false};
    std::atomic<bool> mLastRightAttackFailed{false};

    [[nodiscard]] bool leftActive() const noexcept {
        return mRunning.load() && mLeftEnabled.load();
    }
    [[nodiscard]] bool rightActive() const noexcept {
        return mRightRunning.load() && mRightEnabled.load();
    }
    [[nodiscard]] bool anyActive() const noexcept { return leftActive() || rightActive(); }
};

} // namespace autoclick
