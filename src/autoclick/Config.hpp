#pragma once

#include <string_view>

#include <pl/Config.hpp>

namespace autoclick {

inline constexpr int kMinCps = 1;
inline constexpr int kMaxCps = 20;
inline constexpr int kDefaultCps = 8;

// This aggregate is reflected by Boost.PFR. Keep the field names in sync with
// config/config.json and config/config.schema.json.
struct ModConfig {
    int version = 1;
    int cps = kDefaultCps;
    bool continuousLeft = true;
    bool continuousRight = true;
    bool useMouseInput = false;
    int hudX = 24;
    int hudY = 44;
    int hudScale = 100;
};

} // namespace autoclick

template <> struct pl::config::Schema<autoclick::ModConfig> {
    static constexpr std::string_view title = "autoclick";
    static constexpr std::string_view description =
            "攻击连点设置。左键=手柄 R2/鼠标左键，右键=手柄 L2/鼠标右键；左右持续连点开关各自独立。状态栏可在 HUD 编辑器拖动位置，大小用“状态栏大小（%）”调整。";

    static constexpr FieldSchema field(std::string_view name) {
        if (name == "version") {
            return {
                    .title = "配置版本",
                    .description = "由 autoclick 管理，请勿手动修改。",
                    .minimum = std::nullopt,
                    .maximum = std::nullopt,
                    .readOnly = true,
            };
        }
        if (name == "cps") {
            return {
                    .title = "每秒点击次数（CPS）",
                    .description = "每秒触发攻击的次数，可设置 1–20，默认 8。",
                    .minimum = static_cast<double>(autoclick::kMinCps),
                    .maximum = static_cast<double>(autoclick::kMaxCps),
                    .readOnly = false,
            };
        }
        if (name == "continuousLeft") {
            return {
                    .title = "左键持续连点",
                    .description =
                            "开启：轻点剑图标开始持续左键连点，再轻点停止。关闭：每轻点一次剑图标只触发一次左键攻击。",
                    .minimum = std::nullopt,
                    .maximum = std::nullopt,
                    .readOnly = false,
            };
        }
        if (name == "continuousRight") {
            return {
                    .title = "右键持续连点",
                    .description =
                            "开启：轻点准星图标开始持续右键连点，再轻点停止。关闭：每轻点一次准星图标只触发一次右键使用。",
                    .minimum = std::nullopt,
                    .maximum = std::nullopt,
                    .readOnly = false,
            };
        }
        if (name == "useMouseInput") {
            return {
                    .title = "鼠标输入（备用）",
                    .description =
                            "关闭（默认）：模拟手柄 R2/L2，不隐藏触控按钮。开启：使用 Pojav 原生鼠标左键/右键，可能会隐藏游戏触控按钮。",
                    .minimum = std::nullopt,
                    .maximum = std::nullopt,
                    .readOnly = false,
            };
        }
        if (name == "hudX") {
            return {
                    .title = "状态栏 X",
                    .description = "状态栏左上角的横向位置（像素）。也可在 HUD 编辑器中直接拖动状态栏。",
                    .minimum = 0.0,
                    .maximum = 4000.0,
                    .readOnly = false,
            };
        }
        if (name == "hudY") {
            return {
                    .title = "状态栏 Y",
                    .description = "状态栏左上角的纵向位置（像素）。也可在 HUD 编辑器中直接拖动状态栏。",
                    .minimum = 0.0,
                    .maximum = 4000.0,
                    .readOnly = false,
            };
        }
        if (name == "hudScale") {
            return {
                    .title = "状态栏大小（%）",
                    .description = "状态栏文字大小，范围 50–200，默认 100。",
                    .minimum = 50.0,
                    .maximum = 200.0,
                    .readOnly = false,
            };
        }
        return {};
    }
};
