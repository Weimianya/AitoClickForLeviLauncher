# autoclick

适用于 **LeviLauncher Android 版** 的原生模组（`.levipack`）：攻击连点器。  
**目标版本：Minecraft 基岩版全版本（`minecraft_versions: ["*"]`），仅 arm64-v8a。**

## 功能

- 可在启动器中直接修改的设置：
  - **每秒点击次数（CPS）**：整数，范围 `1–20`，默认 `8`。
  - **左键持续连点**：`continuousLeft`，独立控制“自动/攻击”按钮；开启时点一次开始持续左键连点，再点停止，关闭时每次点击只触发一次攻击。
  - **右键持续连点**：`continuousRight`，独立控制“自动/使用”按钮；开启时点一次开始持续右键使用，再点停止，关闭时每次点击只触发一次使用。
  - **鼠标输入（备用）**：默认关闭（模拟手柄 RT/R2 与 L2）；开启后左键按钮发送 Pojav 鼠标左键、右键按钮发送鼠标右键，可能会让 Minecraft 隐藏触控按钮。
  - **状态栏大小（%）**：`50–200`，默认 `100`，同时缩放状态栏三行文字和可拖动区域。

- **启动器模块列表**里有 `自动攻击` 和 `自动使用` 两个卡片，顶部开关各自独立；这是该方向的总开关，关闭后停用并隐藏对应游戏内按钮。
- 首次出现时两个按钮可能都位于屏幕中央，进入 HUD 编辑器把右键按钮拖开即可，位置会记住。
- 没有红色点击点、没有位置选择。状态栏的位置保存在配置的 `hudX` / `hudY` 中。
- 无需 Root、无障碍服务或额外权限。
- 启动器设置、游戏内 Mod 菜单设置以及运行状态互通，修改后写回 `config.json`。

> 本模组不是独立 APK，而是 LeviLauncher 的 Android 原生模组包。  
> LeviLauncher Android 的扩展机制是运行在游戏进程里的原生库（Preloader SDK），因此交付格式为 `.levipack`。

## 行为说明

- **默认输入（手柄，`useMouseInput=false`）**：“自动/攻击”按钮发送 `KEYCODE_BUTTON_R2`（RT，攻击/破坏）；“自动/使用”按钮发送 `KEYCODE_BUTTON_L2`（LT，使用/放置）。构造 `KeyEvent(ACTION_DOWN/UP, keyCode, source=SOURCE_GAMEPAD)` 调用 `Activity.dispatchKeyEvent`，约 20 ms 后释放。不占用触控 pointer ID，也不发送鼠标或触摸事件，因此不会与摇杆走路冲突，也不会触发鼠标输入模式。
- **鼠标备用（`useMouseInput=true`）**：调用 LeviLauncher 的 `org.levimc.launcher.core.mods.inbuilt.nativemod.PojavControlsMod.setEnabled(true)` 初始化原生桥；左键按钮调用 `nativeSendMouseButton(MotionEvent.BUTTON_PRIMARY, true/false)`，右键按钮调用 `nativeSendMouseButton(MotionEvent.BUTTON_SECONDARY, true/false)`。不调用 `nativeSendPointer`，不移动指针。早期的 Pojav 左键路径在真机确认能攻击；只发送按键、不移动指针及右键路径尚未真机验证。Minecraft 会把鼠标输入视为输入模式切换，可能会隐藏触控按钮。
