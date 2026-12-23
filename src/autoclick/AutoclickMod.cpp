#include "autoclick/AutoclickMod.hpp"
#include "autoclick/Icons.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#include <fmt/format.h>

#include <pl/Mod.hpp>

namespace autoclick {
namespace {

std::optional<int> parseInteger(std::string_view text) {
    int value = 0;
    const char *begin = text.data();
    const char *end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{} || result.ptr != end) {
        return std::nullopt;
    }
    return value;
}

bool parseBoolean(std::string_view text) {
    return text == "true" || text == "1" || text == "True" || text == "TRUE";
}

bool parseFloatValue(std::string_view text, float &value) {
    const std::string owned(text);
    char *end = nullptr;
    const float parsed = std::strtof(owned.c_str(), &end);
    if (end == owned.c_str() || *end != '\0' || !std::isfinite(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

} // namespace

AutoclickMod &AutoclickMod::instance() {
    static AutoclickMod mod;
    return mod;
}

AutoclickMod::AutoclickMod() : mSelf(*ll::mod::NativeMod::current()) {}

AutoclickMod::~AutoclickMod() {
    stopWorker();
    mAttackBridge.shutdown();
}

bool AutoclickMod::load() {
    auto &self = getSelf();
    auto &logger = self.getLogger();

    std::error_code ec;
    std::filesystem::create_directories(self.getDataDir(), ec);
    if (ec) {
        logger.error("Cannot create data directory {}: {}", self.getDataDir().string(),
                     ec.message());
        return false;
    }
    std::filesystem::create_directories(self.getConfigDir(), ec);
    if (ec) {
        logger.error("Cannot create config directory {}: {}", self.getConfigDir().string(),
                     ec.message());
        return false;
    }

    try {
        mConfig.emplace(ModConfig{}, self.getConfigDir() / "config.json",
                        self.getConfigDir() / "config.schema.json");
        if (!mConfig->load()) {
            logger.warn("Config could not be saved; continuing with in-memory settings");
        }

        auto &config = mConfig->value();
        const int clampedCps = std::clamp(config.cps, kMinCps, kMaxCps);
        const int clampedHudX = std::clamp(config.hudX, 0, 4000);
        const int clampedHudY = std::clamp(config.hudY, 0, 4000);
        const int clampedHudScale = std::clamp(config.hudScale, 50, 200);
        bool normalized = false;
        if (clampedCps != config.cps) {
            config.cps = clampedCps;
            normalized = true;
        }
        if (clampedHudX != config.hudX || clampedHudY != config.hudY ||
            clampedHudScale != config.hudScale) {
            config.hudX = clampedHudX;
            config.hudY = clampedHudY;
            config.hudScale = clampedHudScale;
            normalized = true;
        }
        if (normalized) {
            if (!mConfig->save()) {
                logger.warn("Could not persist normalized CPS value");
            }
        }
        mCps.store(config.cps);
        mContinuousLeft.store(config.continuousLeft);
        mContinuousRight.store(config.continuousRight);
        mUseMouseInput.store(config.useMouseInput);
        mHudX.store(clampedHudX);
        mHudY.store(clampedHudY);
        mHudScale.store(clampedHudScale);
    } catch (const std::exception &ex) {
        logger.error("Config load failed, using defaults: {}", ex.what());
        if (!mConfig) {
            mConfig.emplace(ModConfig{}, self.getConfigDir() / "config.json",
                            self.getConfigDir() / "config.schema.json");
        }
        mCps.store(kDefaultCps);
        mContinuousLeft.store(true);
        mContinuousRight.store(true);
        mUseMouseInput.store(false);
        mHudX.store(24);
        mHudY.store(44);
        mHudScale.store(100);
    } catch (...) {
        logger.error("Config load failed with an unknown exception, using defaults");
        if (!mConfig) {
            mConfig.emplace(ModConfig{}, self.getConfigDir() / "config.json",
                            self.getConfigDir() / "config.schema.json");
        }
        mCps.store(kDefaultCps);
        mContinuousLeft.store(true);
        mContinuousRight.store(true);
        mUseMouseInput.store(false);
        mHudX.store(24);
        mHudY.store(44);
        mHudScale.store(100);
    }

    logger.info("autoclick loaded: cps={}, continuousLeft={}, continuousRight={}, "
                "useMouseInput={}, hud=({}, {}) {}%",
                mCps.load(), mContinuousLeft.load(), mContinuousRight.load(),
                mUseMouseInput.load(), mHudX.load(), mHudY.load(), mHudScale.load());
    return true;
}

bool AutoclickMod::enable() {
    auto &self = getSelf();
    auto &logger = self.getLogger();

    if (!mConfig) {
        logger.error("load() did not provide a configuration");
        return false;
    }

    mStopping.store(false);
    mWakeWorker.store(false);
    mRunning.store(false);
    mRightRunning.store(false);
    mLeftEnabled.store(true);
    mRightEnabled.store(true);
    mLastAttackFailed.store(false);
    mLastRightAttackFailed.store(false);

    auto registerDirectionModule = [&](const char *moduleId, const char *title,
                                       const char *description, bool left) {
        auto builder = pl::modmenu::ModuleBuilder(moduleId, title)
                .description(description)
                .defaultEnabled(true)
                .onToggle([this](std::string_view changedId, bool enabled) {
                    onModuleToggle(changedId, enabled);
                })
                .onConfigChanged([this](std::string_view changedId, std::string_view key,
                                        std::string_view value) {
                    onConfigChanged(changedId, key, value);
                })
                .config("cps", "每秒点击次数（CPS）", pl::modmenu::ConfigType::SliderInt,
                        std::to_string(mCps.load()), std::to_string(kMinCps),
                        std::to_string(kMaxCps))
                .config("useMouseInput", "鼠标输入（备用）", pl::modmenu::ConfigType::Toggle,
                        mUseMouseInput.load() ? "true" : "false")
                .config("hudScale", "状态栏大小（%）", pl::modmenu::ConfigType::SliderInt,
                        std::to_string(mHudScale.load()), "50", "200");
        if (left) {
            builder.config("continuousLeft", "左键持续连点", pl::modmenu::ConfigType::Toggle,
                           mContinuousLeft.load() ? "true" : "false");
        } else {
            builder.config("continuousRight", "右键持续连点", pl::modmenu::ConfigType::Toggle,
                           mContinuousRight.load() ? "true" : "false");
        }
        return builder.registerModule();
    };

    const bool leftModuleRegistered = registerDirectionModule(
            LeftModuleId, "自动攻击",
            "左键连点（自动攻击）：点游戏内“自动/攻击”按钮切换，顶部开关控制此方向。"
            "默认手柄 R2 / 鼠标左键。", true);
    if (!leftModuleRegistered) {
        logger.error("Could not register the autoclick attack module");
        return false;
    }
    const bool rightModuleRegistered = registerDirectionModule(
            RightModuleId, "自动使用",
            "右键连点（自动使用）：点游戏内“自动/使用”按钮切换，顶部开关控制此方向。"
            "默认手柄 L2 / 鼠标右键。", false);
    if (!rightModuleRegistered) {
        logger.error("Could not register the autoclick use module");
        pl::modmenu::unregisterModule(LeftModuleId);
        return false;
    }
    logger.info("Mod Menu attack/use modules registered");

    const bool buttonRegistered = registerFloatingButton(
            LeftModuleId, ButtonId, "autoclick 自动攻击按钮", "自动攻击", kButtonBevelPng);
    if (!buttonRegistered) {
        logger.error("Could not register the autoclick floating button");
        pl::modmenu::unregisterModule(LeftModuleId);
        pl::modmenu::unregisterModule(RightModuleId);
        return false;
    }
    const bool rightButtonRegistered = registerFloatingButton(
            RightModuleId, RightButtonId, "autoclick 自动使用按钮", "自动使用", kButtonBevelPng);
    if (!rightButtonRegistered) {
        logger.error("Could not register the autoclick right-click button");
        pl::modmenu::unregisterButton(ButtonId);
        pl::modmenu::unregisterModule(LeftModuleId);
        pl::modmenu::unregisterModule(RightModuleId);
        return false;
    }
    logger.info("Floating attack/use buttons registered");

    std::string bridgeError;
    try {
        if (mAttackBridge.initialize(self.getJavaVM(),
                                     self.getResourceDir() / "attack_bridge.dex",
                                     self.getDataDir(), bridgeError)) {
            logger.info("Attack bridge initialized");
        } else {
            logger.error("Attack bridge initialization failed: {}", bridgeError);
        }
    } catch (const std::exception &ex) {
        logger.error("Attack bridge initialization threw: {}", ex.what());
    } catch (...) {
        logger.error("Attack bridge initialization threw an unknown exception");
    }
    mAttackBridge.prepareButtons();

    try {
        mWorker = std::thread([this] { workerLoop(); });
    } catch (const std::exception &ex) {
        logger.error("Attack worker could not start: {}", ex.what());
    } catch (...) {
        logger.error("Attack worker could not start");
    }

    updateHud();
    logger.info("autoclick enabled");
    return true;
}

bool AutoclickMod::registerFloatingButton(const char *moduleId, const char *buttonId,
                                          const char *displayName, const char *label,
                                          std::span<const unsigned char> icon) {
    return pl::modmenu::ButtonBuilder(buttonId, displayName)
            .moduleId(moduleId)
            .label(label)
            // Hold gives real press feedback: the launcher keeps the button in
            // its active colours until the finger lifts. Start/stop happens on
            // the Down event.
            .behavior(pl::modmenu::ButtonBehavior::Hold)
            .defaultVisible(true)
            // The PNG icon now carries the whole beveled pixel-art face. Keep
            // the launcher's own face almost transparent in the normal state
            // so only the textured icon is visible; the active colour remains
            // a translucent grey overlay that shines through the icon's alpha.
            .stylePreset(pl::modmenu::ButtonStylePreset::Keycap)
            // Keep both backgrounds near-transparent. The ON colour change
            // comes from the live text and the icon tint, never from a light
            // full-view background (which leaked a white halo past the 5dp
            // padding around the beveled texture).
            .styleColors(0x01000000u, 0x01000000u, 0x01000000u)
            .textColor(0xFF2E2E2Eu)
            .activeTextColor(0xFF006A3Au)
            // Equal width/height scales keep every HUD-editor size square.
            .sizeScale(1.25f, 1.25f)
            // Keep the launcher's TextView visible: AttackBridge turns it
            // into two lines (自动/攻击 or 自动/使用) and recolors it while ON.
            .pngIcon(icon, false)
            .onEvent([this](std::string_view pressedId,
                            pl::modmenu::ButtonEvent event, float value) {
                onButtonEvent(pressedId, event, value);
            })
            .registerButton();
}

bool AutoclickMod::disable() {
    mLeftEnabled.store(false);
    mRightEnabled.store(false);
    mRunning.store(false);
    mRightRunning.store(false);
    stopWorker();

    pl::modmenu::unregisterButton(RightButtonId);
    pl::modmenu::unregisterButton(ButtonId);
    pl::modmenu::unregisterModule(RightModuleId);
    pl::modmenu::unregisterModule(LeftModuleId);
    mAttackBridge.shutdown();
    getSelf().getLogger().info("autoclick disabled");
    return true;
}

bool AutoclickMod::unload() {
    stopWorker();
    mAttackBridge.shutdown();
    mConfig.reset();
    return true;
}

void AutoclickMod::onModuleToggle(std::string_view moduleId, bool enabled) {
    const bool left = moduleId == LeftModuleId;
    const bool right = moduleId == RightModuleId;
    if (!left && !right) {
        return;
    }

    if (left) {
        mLeftEnabled.store(enabled);
    } else {
        mRightEnabled.store(enabled);
    }

    if (enabled) {
        updateHud();
        mAttackBridge.prepareButtons();
        getSelf().getLogger().info("{} module switched on", left ? "Attack" : "Use");
        return;
    }

    if (left) {
        stopContinuous();
        mAttackBridge.setButtonRunning(ButtonId, false);
    } else {
        stopRightContinuous();
        mAttackBridge.setButtonRunning(RightButtonId, false);
    }
    mWakeWorker.store(true);
    mWorkerCv.notify_all();
    updateHud();
    getSelf().getLogger().info("{} module switched off", left ? "Attack" : "Use");
}

void AutoclickMod::onConfigChanged(std::string_view moduleId, std::string_view key,
                                   std::string_view value) {
    if ((moduleId != LeftModuleId && moduleId != RightModuleId) || !mConfig) {
        return;
    }

    auto &logger = getSelf().getLogger();
    bool changed = false;

    if (key == "cps") {
        const auto parsed = parseInteger(value);
        if (!parsed || *parsed < kMinCps || *parsed > kMaxCps) {
            logger.warn("Rejected CPS value '{}'; expected an integer in [{}, {}]", value,
                        kMinCps, kMaxCps);
            updateHud();
            return;
        }
        if (mCps.exchange(*parsed) != *parsed) {
            changed = true;
            logger.info("CPS set to {}", *parsed);
        }
        mConfig->value().cps = *parsed;
    } else if (key == "continuousLeft") {
        const bool parsed = parseBoolean(value);
        if (mContinuousLeft.exchange(parsed) != parsed) {
            changed = true;
            logger.info("Left continuous mode set to {}", parsed);
        }
        mConfig->value().continuousLeft = parsed;
        if (!parsed) {
            stopContinuous();
        }
    } else if (key == "continuousRight") {
        const bool parsed = parseBoolean(value);
        if (mContinuousRight.exchange(parsed) != parsed) {
            changed = true;
            logger.info("Right continuous mode set to {}", parsed);
        }
        mConfig->value().continuousRight = parsed;
        if (!parsed) {
            stopRightContinuous();
        }
    } else if (key == "useMouseInput") {
        const bool parsed = parseBoolean(value);
        if (mUseMouseInput.exchange(parsed) != parsed) {
            changed = true;
            logger.info("Input mode set to {}",
                        parsed ? "mouse (Pojav native)" : "gamepad R2/L2");
        }
        mConfig->value().useMouseInput = parsed;
    } else if (key == "hudScale") {
        const auto parsed = parseInteger(value);
        if (!parsed || *parsed < 50 || *parsed > 200) {
            logger.warn("Rejected HUD scale '{}'; expected an integer in [50, 200]", value);
            updateHud();
            return;
        }
        if (mHudScale.exchange(*parsed) != *parsed) {
            changed = true;
            logger.info("Status HUD scale set to {}%", *parsed);
        }
        mConfig->value().hudScale = *parsed;
    } else if (key == "hudX" || key == "hudY") {
        // HUDOverlay sends the dragged element's top-left as a float string.
        float coordinate = 0.0f;
        if (!parseFloatValue(value, coordinate)) {
            logger.warn("Rejected invalid HUD position '{}'", value);
            return;
        }
        const int parsed = std::clamp(static_cast<int>(std::lround(coordinate)), 0, 4000);
        if (key == "hudX") {
            changed = mHudX.exchange(parsed) != parsed;
            mConfig->value().hudX = parsed;
        } else {
            changed = mHudY.exchange(parsed) != parsed;
            mConfig->value().hudY = parsed;
        }
    } else {
        return;
    }

    // onConfigChanged is called from the launcher's UI callback. Make sure the
    // next slider/toggle edit is written to config.json so the launcher's
    // "configure mod" page and the next game session see the same value.
    if (!saveCurrentConfig("Mod Menu setting change")) {
        logger.warn("Could not save config.json after changing {}", key);
    }

    if (changed) {
        mWakeWorker.store(true);
        mWorkerCv.notify_all();
        updateHud();
    }
}

bool AutoclickMod::saveCurrentConfig(std::string_view reason) {
    if (!mConfig) {
        return false;
    }
    const bool saved = mConfig->save();
    if (saved) {
        getSelf().getLogger().debug("Saved config ({})", reason);
    }
    return saved;
}

void AutoclickMod::onButtonEvent(std::string_view buttonId, pl::modmenu::ButtonEvent event,
                                 float value) {
    (void)value;
    // Both buttons use ButtonBehavior::Hold for press feedback. Their Down
    // event fires once per press. On Up the launcher has just reset its
    // transient active colours; re-post the steady ON state so a running
    // direction stays highlighted for the whole usage period.
    const bool rightButton = buttonId == RightButtonId;
    if (buttonId != ButtonId && !rightButton) {
        return;
    }
    if (event == pl::modmenu::ButtonEvent::Up) {
        const bool enabled = rightButton ? mRightEnabled.load() : mLeftEnabled.load();
        const bool running =
                enabled && (rightButton ? mRightRunning.load() : mRunning.load());
        mAttackBridge.setButtonRunning(rightButton ? RightButtonId : ButtonId, running);
        return;
    }
    if (event != pl::modmenu::ButtonEvent::Down) {
        return;
    }
    if (rightButton ? !mRightEnabled.load() : !mLeftEnabled.load()) {
        return;
    }

    if (rightButton) {
        if (mContinuousRight.load()) {
            if (mRightRunning.load()) {
                stopRightContinuous();
            } else {
                startRightContinuous();
            }
        } else {
            performRightClickOnce();
        }
    } else {
        if (mContinuousLeft.load()) {
            if (mRunning.load()) {
                stopContinuous();
            } else {
                startContinuous();
            }
        } else {
            performAttackOnce();
        }
    }
}

void AutoclickMod::startContinuous() {
    if (mRunning.exchange(true)) {
        return;
    }
    mAttackBridge.setButtonRunning(ButtonId, true);
    mWakeWorker.store(true);
    mWorkerCv.notify_all();
    updateHud();
    getSelf().getLogger().info("Continuous attacking started at {} CPS", mCps.load());
}

void AutoclickMod::stopContinuous() {
    if (!mRunning.exchange(false)) {
        return;
    }
    mAttackBridge.setButtonRunning(ButtonId, false);
    mWakeWorker.store(true);
    mWorkerCv.notify_all();
    updateHud();
    getSelf().getLogger().info("Continuous attacking stopped");
}

void AutoclickMod::startRightContinuous() {
    if (mRightRunning.exchange(true)) {
        return;
    }
    mAttackBridge.setButtonRunning(RightButtonId, true);
    mWakeWorker.store(true);
    mWorkerCv.notify_all();
    updateHud();
    getSelf().getLogger().info("Right-click use started at {} CPS", mCps.load());
}

void AutoclickMod::stopRightContinuous() {
    if (!mRightRunning.exchange(false)) {
        return;
    }
    mAttackBridge.setButtonRunning(RightButtonId, false);
    mWakeWorker.store(true);
    mWorkerCv.notify_all();
    updateHud();
    getSelf().getLogger().info("Right-click use stopped");
}

void AutoclickMod::stopWorker() {
    mAttackBridge.setButtonRunning(ButtonId, false);
    mAttackBridge.setButtonRunning(RightButtonId, false);
    mStopping.store(true);
    mRunning.store(false);
    mRightRunning.store(false);
    mWakeWorker.store(true);
    mWorkerCv.notify_all();
    if (mWorker.joinable()) {
        mWorker.join();
    }
    mStopping.store(false);
}

void AutoclickMod::workerLoop() {
    using Clock = std::chrono::steady_clock;

    while (true) {
        std::unique_lock lock(mWorkerMutex);
        mWorkerCv.wait(lock, [this] {
            return mStopping.load() || mWakeWorker.load() ||
                   anyActive();
        });
        if (mStopping.load()) {
            return;
        }
        if (!anyActive()) {
            mWakeWorker.store(false);
            lock.unlock();
            continue;
        }
        mWakeWorker.store(false);
        lock.unlock();

        Clock::time_point next = Clock::now();
        while (anyActive() && !mStopping.load()) {
            const int cps = std::clamp(mCps.load(), kMinCps, kMaxCps);
            const auto interval = std::chrono::nanoseconds(
                    static_cast<std::int64_t>(std::llround(1'000'000'000.0 / cps)));
            const auto due = next + interval;

            std::unique_lock waitLock(mWorkerMutex);
            while (!mStopping.load() && anyActive() &&
                   !mWakeWorker.load() && Clock::now() < due) {
                mWorkerCv.wait_until(waitLock, due);
            }
            const bool woke = mWakeWorker.exchange(false);
            waitLock.unlock();

            if (mStopping.load() || !anyActive()) {
                break;
            }
            if (woke) {
                next = Clock::now();
                continue;
            }
            if (Clock::now() < due) {
                continue;
            }

            // Re-check once more right before dispatching: a stop request may
            // have raced with the timer expiry.
            if (leftActive()) {
                performAttackOnce();
            }
            if (rightActive()) {
                performRightClickOnce();
            }

            const auto finished = Clock::now();
            // Do not accumulate a backlog (e.g. after a long frame hitch) and
            // burst clicks to catch up.
            next = (finished - due > interval) ? finished : due;
        }
    }
}

void AutoclickMod::performAttackOnce() {
    std::string error;
    const bool ok = mAttackBridge.postAttack(kAttackHoldMs, mUseMouseInput.load(), false, error);
    const bool wasFailing = mLastAttackFailed.exchange(!ok);
    if (!ok && !wasFailing) {
        getSelf().getLogger().warn("Cannot inject attack input: {}", error);
    } else if (ok && wasFailing) {
        getSelf().getLogger().info("Attack input recovered");
    }
}

void AutoclickMod::performRightClickOnce() {
    std::string error;
    const bool ok = mAttackBridge.postAttack(kAttackHoldMs, mUseMouseInput.load(), true, error);
    const bool wasFailing = mLastRightAttackFailed.exchange(!ok);
    if (!ok && !wasFailing) {
        getSelf().getLogger().warn("Cannot inject right-click input: {}", error);
    } else if (ok && wasFailing) {
        getSelf().getLogger().info("Right-click input recovered");
    }
}

void AutoclickMod::updateHud() {
    const bool leftEnabled = mLeftEnabled.load();
    const bool rightEnabled = mRightEnabled.load();
    if (!leftEnabled && !rightEnabled) {
        pl::modmenu::submitDrawCommands(LeftModuleId, {});
        pl::modmenu::submitDrawCommands(RightModuleId, {});
        pl::modmenu::submitHudEditorElements(LeftModuleId, {});
        pl::modmenu::submitHudEditorElements(RightModuleId, {});
        return;
    }

    const int cps = mCps.load();
    const bool leftOn = leftActive();
    const bool rightOn = rightActive();
    const bool anyOn = leftOn || rightOn;
    const float x = static_cast<float>(mHudX.load());
    const float y = static_cast<float>(mHudY.load());
    const float scale = static_cast<float>(std::clamp(mHudScale.load(), 50, 200)) / 100.0f;
    const float titleSize = 36.0f * scale;
    const float statusSize = 30.0f * scale;
    const float titleY = y + titleSize * 0.9f;
    const float statusY = titleY + titleSize + 4.0f * scale;
    const float stateY = statusY + statusSize + 4.0f * scale;
    // Left and right states are separate literal ON/OFF tokens, each with its
    // own colour (soft green while that direction runs, pale grey-white idle).
    const std::uint32_t titleColor = anyOn ? 0xFFB8FFE6u : 0xFFE4EEEAu;
    const std::uint32_t leftColor = leftOn ? 0xFFB8FFE6u : 0xFFE4EEEAu;
    const std::uint32_t rightColor = rightOn ? 0xFFB8FFE6u : 0xFFE4EEEAu;
    const float backgroundBits = std::bit_cast<float>(std::uint32_t{0xA0000000u});

    const std::array<pl::modmenu::DrawCommand, 4> commands{{
            {
                    .type = pl::modmenu::DrawCommandType::Text,
                    .x = x,
                    .y = titleY,
                    .w = 0.0f,
                    .h = 0.0f,
                    .x3 = backgroundBits,
                    .y3 = 0.0f,
                    .color = titleColor,
                    .size = titleSize,
                    .text = "autoclick",
                    .fontId = {},
                    .imageId = {},
            },
            {
                    .type = pl::modmenu::DrawCommandType::Text,
                    .x = x,
                    .y = statusY,
                    .w = 0.0f,
                    .h = 0.0f,
                    .x3 = backgroundBits,
                    .y3 = 0.0f,
                    .color = titleColor,
                    .size = statusSize,
                    .text = fmt::format("{} CPS", cps),
                    .fontId = {},
                    .imageId = {},
            },
            {
                    .type = pl::modmenu::DrawCommandType::Text,
                    .x = x,
                    .y = stateY,
                    .w = 0.0f,
                    .h = 0.0f,
                    .x3 = backgroundBits,
                    .y3 = 0.0f,
                    .color = leftColor,
                    .size = statusSize,
                    .text = leftOn ? "L  ON" : "L  OFF",
                    .fontId = {},
                    .imageId = {},
            },
            {
                    .type = pl::modmenu::DrawCommandType::Text,
                    .x = x + 110.0f * scale,
                    .y = stateY,
                    .w = 0.0f,
                    .h = 0.0f,
                    .x3 = backgroundBits,
                    .y3 = 0.0f,
                    .color = rightColor,
                    .size = statusSize,
                    .text = rightOn ? "R  ON" : "R  OFF",
                    .fontId = {},
                    .imageId = {},
            },
    }};
    // The whole status block is one HUD-editor element. Dragging it sends
    // hudX/hudY (the element's top-left) through onConfigChanged.
    const std::array<pl::modmenu::HudEditorElement, 1> elements{{
            {
                    .elementId = "autoclick.status",
                    .displayName = "autoclick 状态栏",
                    .positionKeyX = "hudX",
                    .positionKeyY = "hudY",
                    .snapGroup = {},
                    .x = x,
                    .y = y,
                    .width = 240.0f * scale,
                    .height = titleSize + 2.0f * statusSize + 16.0f * scale,
                    .gridSize = 0.0f,
                    .snapThreshold = 12.0f,
                    .gridGap = 4.0f,
                    .snapFlags = pl::modmenu::HudSnapElements |
                                 pl::modmenu::HudSnapScreenCenter,
            },
    }};

    // Both modules can be enabled at once. Draw the one shared status once:
    // the left module owns it while enabled, otherwise the right module does.
    const char *owner = leftEnabled ? LeftModuleId : RightModuleId;
    const char *other = leftEnabled ? RightModuleId : LeftModuleId;
    pl::modmenu::submitDrawCommands(
            owner, std::span<const pl::modmenu::DrawCommand>(commands));
    pl::modmenu::submitHudEditorElements(
            owner, std::span<const pl::modmenu::HudEditorElement>(elements));
    pl::modmenu::submitDrawCommands(other, {});
    pl::modmenu::submitHudEditorElements(other, {});
}

} // namespace autoclick

PL_REGISTER_MOD(autoclick::AutoclickMod, autoclick::AutoclickMod::instance())
