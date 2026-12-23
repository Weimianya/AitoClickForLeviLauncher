# autoclick

适用于 **LeviLauncher Android 版** 的原生模组（`.levipack`）：攻击连点器。  
**目标版本：Minecraft 基岩版全版本（`minecraft_versions: ["*"]`），仅 arm64-v8a。**

> 当前版本 `1.3`（按你的要求重置版本号，功能保持最新）：**静止的持续高亮，不闪烁，也没有白边**。旧版每 170 ms 的交替已删除；现在 ON 期间文字一直为绿色 `#006A3A`，键面图标叠一层半透明绿色 `#662E8B55`，整个使用期间保持；OFF 恢复深灰文字。浅灰全屏背景 `#FFC6C6C6` 不再使用——此前它会填满按钮的 5dp padding，在纹理外露出一圈白边。松手时启动器仍会把瞬时高亮重置回普通，所以 `ButtonEvent::Up` 会再次调用 `setButtonRunning(...)` 把持续 ON 状态补回来。双卡片独立开关和 2×2 文字排布保持不变。仍为全版本通配。

## 功能

- 可在启动器中直接修改的设置：
  - **每秒点击次数（CPS）**：整数，范围 `1–20`，默认 `8`。
  - **左键持续连点**：`continuousLeft`，独立控制“自动/攻击”按钮；开启时点一次开始持续左键连点，再点停止，关闭时每次点击只触发一次攻击。
  - **右键持续连点**：`continuousRight`，独立控制“自动/使用”按钮；开启时点一次开始持续右键使用，再点停止，关闭时每次点击只触发一次使用。
  - **鼠标输入（备用）**：默认关闭（模拟手柄 RT/R2 与 L2）；开启后左键按钮发送 Pojav 鼠标左键、右键按钮发送鼠标右键，可能会让 Minecraft 隐藏触控按钮。
  - **状态栏大小（%）**：`50–200`，默认 `100`，同时缩放状态栏三行文字和可拖动区域。
- 游戏内只显示：
  - 一个可移动、可缩放的 ON/OFF 状态栏（第一行 `autoclick`，第二行 `<数字> CPS`，第三行 `L ON/OFF` 和 `R ON/OFF`）；
  - 两个 Minecraft 风格立体像素文字按钮：`自动/攻击`（左键攻击连点）和 `自动/使用`（右键使用连点），每个按钮的四个字按 2×2 排布。
- **启动器模块列表**里有 `自动攻击` 和 `自动使用` 两个卡片，顶部开关各自独立；这是该方向的总开关，关闭后停用并隐藏对应游戏内按钮。
- 首次出现时两个按钮可能都位于屏幕中央，进入 HUD 编辑器把右键按钮拖开即可，位置会记住。
- 没有红色点击点、没有位置选择。状态栏的位置保存在配置的 `hudX` / `hudY` 中。
- 无需 Root、无障碍服务或额外权限。
- 启动器设置、游戏内 Mod 菜单设置以及运行状态互通，修改后写回 `config.json`。

> 本模组不是独立 APK，而是 LeviLauncher 的 Android 原生模组包。  
> LeviLauncher Android 的扩展机制是运行在游戏进程里的原生库（Preloader SDK），因此交付格式为 `.levipack`。

## 安装

1. 在 LeviLauncher 中选择任意要使用的 Minecraft 实例。
2. 先删除旧版 `autoclick`，再导入：
[`dist/autoclick-1.3-all-arm64-v8a.levipack`](dist/autoclick-1.3-all-arm64-v8a.levipack)
3. 确认该实例已启用模组 `autoclick`，然后从这个实例启动游戏。
4. 游戏版本不限；若设备不是 `arm64-v8a`（64 位 ARM），请不要强行导入。

## 在启动器里设置

1. 打开 LeviLauncher → 对应实例的 **模组** 页面，搜索并展开 **autoclick**。这里现在有 **自动攻击** 和 **自动使用** 两个卡片。
2. 每个卡片右上角都有独立的总开关：关闭 `自动攻击` 会停止并隐藏左键按钮，关闭 `自动使用` 会停止并隐藏右键按钮；两个可以分别打开或关闭。
3. 点卡片上的齿轮配置：
   - `每秒点击次数（CPS）`：改 `cps`，允许 `1–20`。
   - `左键持续连点`：改 `continuousLeft`，控制左键按钮是持续连点还是一次点击。
   - `右键持续连点`：改 `continuousRight`，控制右键按钮是持续连点还是一次点击。
   - `鼠标输入（备用）`：改 `useMouseInput` 的开关，默认 `false`（手柄 R2/L2）；`true` 为 Pojav 鼠标左键/右键。
   - `状态栏大小（%）`：改 `hudScale`，允许 `50–200`，默认 `100`。
4. 主启动器/游戏内配置页还提供 `hudX` / `hudY`（状态栏 X/Y，也可在 HUD 编辑器中拖动）。点击保存后写回 `config.json`，改动立即生效。

游戏运行后，也可以从游戏内的 Mod 菜单调整同样这些设置：改动会立即生效并自动写回 `config.json`。

模组不再读写任何点击点坐标。旧版本留下的 `data/clickpoint.txt` 会被忽略。

## 使用方法

1. 从实例启动游戏。状态栏默认显示在左上角：
   - 第一行：`autoclick`
   - 第二行：`8 CPS`
   - 第三行：`L  OFF  R  OFF`（左键运行时左侧变 `L  ON`，右键运行时右侧变 `R  ON`，两路独立；数字随 CPS 变化）
2. 屏幕中央出现两个 Minecraft 风格立体像素**文字**悬浮按钮：上方两行 `自动` / `攻击` = 左键连点，上方两行 `自动` / `使用` = 右键连点（每行两字，2×2 排布）。两者都是半透明灰色正方形、按下时高亮。首次出现时两个按钮可能默认重叠，进入 **HUD 编辑器** 把右键按钮拖到另一个位置即可（位置会记住）。
3. **调整状态栏**：点开游戏内的 Mod 菜单悬浮按钮 → **HUD 编辑器** → 拖动 `autoclick 状态栏` 的方框即可移动。状态栏文字大小在启动器/游戏内 Mod 配置的 **“状态栏大小（%）”** 中调整；退出后状态栏仍然显示（它是常驻 HUD）。
4. **左键连点**：拿好武器/工具，把准星对准目标，轻点 **自动/攻击** 按钮：
   - `左键持续连点 = 开`：立即按 CPS 持续触发攻击；再轻点一次按钮停止。
   - `左键持续连点 = 关`：每轻点一次按钮只触发一次攻击。
5. **右键连点**：轻点 **自动/使用** 按钮，会按同样 CPS 持续触发右键（使用物品/放置方块）；再点一次停止。两路可以同时开启。
6. 默认**手柄模式**下，左键=RT/R2（攻击），右键=L2（使用/放置）。如果默认方式在真机上不能触发，可在启动器配置里打开 **“鼠标输入（备用）”**：左键=鼠标左键，右键=鼠标右键，不再移动指针；鼠标输入可能让 Minecraft 隐藏触控按钮。
7. 正在连点时也可以调整 CPS 或模式，不需要重启游戏。退出游戏或关闭对应卡片开关后停止。

### HUD 与视觉元素

- 状态栏默认左上角 `hudX=24, hudY=44`（`autoclick` 基线下移到约 `76 px`），默认字号分别是 `36 px` 和 `30 px`。
- 状态栏是分开的 **ON/OFF 文字**：第一行 `autoclick`，第二行 `<数字> CPS`，第三行 `L  ON/OFF`（左键）和 `R  ON/OFF`（右键）。左键运行时 `L ON` 及其颜色为浅绿 `#B8FFE6`，否则浅灰白 `#E4EEEA`；右键的 `R ON/OFF` 用自己的颜色独立显示。第一、二行在任一路运行时也显示浅绿，两路都空闲时为浅灰白。
- 状态栏注册为 HUD 编辑器元素 **`autoclick 状态栏`**（默认拖动框 `240×112 px`）。在 HUD 编辑器中拖动会通过 `hudX` / `hudY` 回调更新位置并自动保存到 `config.json`。
- 状态栏大小由 **“状态栏大小（%）”**（`hudScale`，50–200）控制：文字大小和 HUD 编辑器拖动框一起缩放。当前 LeviLauncher 的 HUD 编辑器尺寸滑条只作用于启动器内置控件和外部按钮，不回调外部文字元素，所以状态栏大小在这里配置。
- 两个按钮都用 `ButtonBehavior::Hold`。普通和选中状态都把**整个外部视图**的背景保持为接近透明的 `0x01000000`：真正的立体键面来自 PNG 纹理，避免浅色背景填满 5dp padding 露出“白边”。ON 的颜色变化只作用在键面与文字上。`Down` 事件负责开始/停止连点。`sizeScale(1.25, 1.25)` 保证宽高始终相等，是真正的正方形；在 HUD 编辑器里用外部按钮的尺寸滑条放大缩小仍保持正方形。
- 两个按钮都通过 `pngIcon(..., false)` 使用 84×84 的**无字立体像素键面纹理**（深色像素外边框、上/左高光、下/右阴影、半透明灰色面）。文字由启动器的 TextView 实时绘制：左键上行 `自动`、下行 `攻击`；右键上行 `自动`、下行 `使用`。`AttackBridge.prepareButtonLabels()` 会在按钮视图创建后把 `setSingleLine(true)` 的标签改成两行、居中并保留 2×2 排布。
- **ON 状态是静止高亮，不闪烁**：任意按钮运行期间，原生侧调用 `AttackBridge.setButtonRunning(buttonId, true)`；DEX 保存 `ButtonVisual(view, label, icon)`，把文字设为 `#006A3A`，并对图标 `ImageView` 应用 `PorterDuff.Mode.SRC_ATOP` 的半透明绿色滤镜 `0x662E8B55`，背景保持 `0x01000000`。没有定时器、没有交替；OFF 时文字恢复 `#2E2E2E`、清除图标滤镜。松手时启动器会调用自己的 `updateActiveVisual()` 把文字/高亮复位，因此 `AutoclickMod::onButtonEvent` 收到 `ButtonEvent::Up` 后会再次调用 `setButtonRunning(buttonId, running?)`，在连点仍进行时补回高亮。改色通过反射访问启动器的 `externalButtonOverlayMap` → `overlayView` → TextView/ImageView；失败只会少掉文字样式或高亮，不影响输入。

### 游戏里看不到“连点”按钮

游戏内 Mod 菜单的 **外部** 页显示 `0 / 15`、同时没有 `autoclick`，说明本次启动没有注册任何外部模组。请检查：

1. 回到主启动器界面，进入当前实例的 **模组** 页面，确认 `autoclick` 已启用。
2. 确认安装模组的实例就是实际启动的实例，然后完全退出游戏并重新启动。
3. 若仍不出现，可打开 LeviLauncher 的 **设置 → 基础设置 → 显示日志悬浮窗**，在游戏里筛选 `autoclick` 或 `bridge`；也可用 adb：
   ```powershell
   adb logcat -d | findstr /I "autoclick Preloader ModNativeLoader ModManager" > autoclick-log.txt
   ```
   常见日志：`Attack bridge initialization failed: ...`（输入桥接初始化失败）、`Failed to enable C++ lifecycle mod autoclick`、`Failed to load mod library ...`。

## 行为说明

- **默认输入（手柄，`useMouseInput=false`）**：“自动/攻击”按钮发送 `KEYCODE_BUTTON_R2`（RT，攻击/破坏）；“自动/使用”按钮发送 `KEYCODE_BUTTON_L2`（LT，使用/放置）。构造 `KeyEvent(ACTION_DOWN/UP, keyCode, source=SOURCE_GAMEPAD)` 调用 `Activity.dispatchKeyEvent`，约 20 ms 后释放。不占用触控 pointer ID，也不发送鼠标或触摸事件，因此不会与摇杆走路冲突，也不会触发鼠标输入模式。
- **鼠标备用（`useMouseInput=true`）**：调用 LeviLauncher 的 `org.levimc.launcher.core.mods.inbuilt.nativemod.PojavControlsMod.setEnabled(true)` 初始化原生桥；左键按钮调用 `nativeSendMouseButton(MotionEvent.BUTTON_PRIMARY, true/false)`，右键按钮调用 `nativeSendMouseButton(MotionEvent.BUTTON_SECONDARY, true/false)`。不调用 `nativeSendPointer`，不移动指针。早期的 Pojav 左键路径在真机确认能攻击；只发送按键、不移动指针及右键路径尚未真机验证。Minecraft 会把鼠标输入视为输入模式切换，可能会隐藏触控按钮。
- **已彻底删除的触摸方案**：早期曾使用 `MotionEvent` 合成触摸（指针 ID 0），会和真实手指共用 pointer ID。按住摇杆走路时，合成的 DOWN/UP 会打断/抢占摇杆触控，导致移动和视角乱跳。现在不再存在 `obtainTouch`、`SOURCE_TOUCHSCREEN`、`dispatchTouchEventToGame` 或任何触摸注入代码。
- **状态栏 HUD 元素**：只提交一个名为 `autoclick 状态栏` 的 `HudEditorElement`，位置键为 `hudX` / `hudY`，不在编辑器时仍正常绘制。拖动回调经 `onConfigChanged` 更新位置、写入 `config.json`，并重新提交四条文本和元素框。状态文字随 CPS/运行状态更新为 `ON`/`OFF`，并恢复运行中浅绿、空闲浅灰白的颜色变化。
- **旧的红色点击点已删除**：没有 `CircleFilled` 圆点绘制、`clickX`/`clickY` 回调、`clickpoint.txt` 读写、`mClickX/mClickY/mHudEditorOpen` 状态，也没有轮询 `hudOverlay.isHudEditorMode()`；`AttackBridge` 没有 `isHudEditorOpen()`。
- **DEX 加载修复**：从 `.levipack` 的 `resources/attack_bridge.dex` 读入内存，用 `dalvik.system.InMemoryDexClassLoader(ByteBuffer, parentClassLoader)` 加载 `org.autoclick.AttackBridge`。不再把 DEX 写到共享存储的 `data/attack_bridge.dex`（Android 会报 `SecurityException: Writable dex file ... is not allowed`），启动时会删除旧 staging 文件和旧的 `data/dex` 缓存。
- **不要求 `Activity.hasWindowFocus()`**：启动器的悬浮按钮、Mod 菜单或日志悬浮窗可能让游戏 Activity 暂时不是焦点窗口；现在只跳过正在结束/已销毁的 Activity。
- 每个方向首次进入发送函数时输出 `click dispatch active: input=gamepad-rt` / `gamepad-lt`（默认）或 `mouse-left` / `mouse-right`（备用）；手柄模式的前两次按键还会输出 `gamepad-rt down: handled=...` / `gamepad-lt down: handled=...` 等。`handled` 是 `Activity.dispatchKeyEvent` 的返回值。
- 已发出 `DOWN` 一定会补发 `UP`，不会让按键卡住。改变 CPS 或模式不需要重启游戏。
- 部分服务器禁止自动点击，使用前请确认服务器规则允许；建议先在单人/隔离测试实例中验证。

## 从源码构建

要求：

- Android SDK，Android NDK r27 或更新版本（本包用 NDK r27d、Clang 18.0.4、API 28 构建）
- CMake ≥ 3.22、Ninja
- Windows PowerShell 5.1+ 或 PowerShell 7
- 只有重新生成 Java 桥接 DEX 时才需要 JDK 和 Android build-tools

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 `
  -Ndk "C:\Android\Sdk\ndk\27.2.12479018"
```

如果 `cmake`、`ninja` 不在 PATH，可额外传 `-Cmake`、`-Ninja` 的完整路径。脚本会编译 `arm64-v8a` 的 `libautoclick.so` 并输出 `.levipack` 到 `dist/`。

重新生成 Java 桥接（`resources/attack_bridge.dex` 已随源码提供）：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-bridge.ps1
```

### 源码结构

| 路径 | 作用 |
| --- | --- |
| [`src/autoclick/AutoclickMod.cpp`](src/autoclick/AutoclickMod.cpp) | 生命周期、两个独立 Mod Menu 模块与开关、自动/攻击与自动/使用文字按钮、左右键连点状态机、CPS 定时、可移动 ON/OFF 状态栏与配置 |
| [`src/autoclick/Icons.hpp`](src/autoclick/Icons.hpp) | 一张 84×84 无字立体像素键面 PNG 纹理的字节数据（两块按钮共用，文字由 TextView 绘制） |
| [`src/autoclick/Config.hpp`](src/autoclick/Config.hpp) | 类型化配置和中文的启动器设置元数据 |
| [`src/autoclick/AttackBridge.cpp`](src/autoclick/AttackBridge.cpp) | JNI：内存加载桥接 DEX、取得当前 Activity、投递一次攻击 |
| [`tools/AttackBridge.java`](tools/AttackBridge.java) | 左键=R2/鼠标左键，右键=L2/鼠标右键；两个外部按钮的 ON 动画。无触摸代码 |
| [`tools/preloader_import.cpp`](tools/preloader_import.cpp) | 仅用于链接 `libpreloader.so` 的导入存根，不进入安装包 |
| [`config/config.schema.json`](config/config.schema.json) | 启动器配置编辑页使用的 JSON Schema（CPS、左右持续开关、鼠标输入、状态栏位置和大小） |
| [`manifest.json`](manifest.json) | `.levipack` 清单，`minecraft_versions = ["*"]`（全版本通配） |
| [`third_party/`](third_party/) | SDK 公共头文件和编译依赖（附各自许可证） |

## 已验证与未验证

已在本机构建链和 Android 16（API 36）x86_64 模拟器上完成：

- D8 生成的 `attack_bridge.dex` 可被 `dexdump` 解析，包含 `AttackBridge`、`$1`–`$6` 匿名内部类与 `AttackBridge$ButtonVisual`，静态方法包含 `postAttack(Activity, int, boolean, boolean)`、`setButtonRunning(String, boolean)`、`prepareButtonLabels()`；已无 `isHudEditorOpen`、`obtainTouch`、`dispatchTouchEventToGame` 等点击点/触摸方法；
- `autoclick/tools/preloader_import.cpp` 重新定义了 `submitHudEditorElements` 链接桩，`libautoclick.so` 引用它并在运行时绑定启动器真实导出；HUD 提交四条文本命令及一个 `autoclick 状态栏` 的 `HudEditorElement`（位置键 `hudX` / `hudY`）；
- 把真实的 `src/autoclick/AttackBridge.cpp` 编译成 x86_64 测试库，在模拟器中用相同包名的 `MinecraftActivityState.getCurrentActivity()` 桩类跑完整 JNI → DEX → Activity 路径：`NATIVE_RESULT=OK`；测试 Activity 同时收到 `ACTIVITY_KEY action=0 keyCode=105 source=1025 repeat=0`（R2/左键）与 `action=0 keyCode=104 source=1025 repeat=0`（L2/右键），约 26 ms 后分别收到 `action=1`，并调用了新的 `setButtonRunning`（模拟环境缺少启动器类，只记录动画不可用，不影响输入）。日志见 [`docs/emulator-left-right-test.log`](docs/emulator-left-right-test.log)；测试桩没有游戏手柄消费逻辑，因此 `handled=false` 只说明 Activity 收到按键，不能说明 Minecraft 已执行攻击；
- 之前用保留旧 `data/attack_bridge.dex` 数据的覆盖安装验证了 `InMemoryDexClassLoader` 加载成功，旧写盘缓存会被清理；当前 1.3 沿用同一加载代码；
- 旧的 170 ms 交替 ON 动画已整体删除（用户反馈仍觉闪烁），替换为无定时器的静止高亮：`ButtonVisual` 保存 `view/label/icon`，ON 时文字 `#006A3A`、图标 `setColorFilter(0x662E8B55, SRC_ATOP)`、整视图背景始终 `0x01000000`（避免 5dp padding 的白边）；`ButtonEvent::Up` 后再次 `setButtonRunning`，补回被启动器瞬时复位的高亮；
- 当前 1.3 模拟器用假 `InbuiltOverlayManager` 的两个 `GradientDrawable + ImageView + TextView` 外部按钮验证：`自动|攻击`、`自动|使用` 始终 `lines=2`；连续 16 次采样（约 110 ms 间隔）都显示 `textColor=#ff006a3a bg=#1000000 tint=true`，不再交替、不再出现浅色全屏背景。日志见 [`docs/emulator-steady-highlight-test.log`](docs/emulator-steady-highlight-test.log)。该测试使用假按钮视图，真实启动器里的字号/排版观感仍需真机确认；
- `libautoclick.so` 为 `ELF64 AArch64`，导出 `PLGetModRegistration`，依赖 Android 系统库、`libc++_shared.so` 以及启动器已加载的 `libpreloader.so`；
- `.levipack` 包含 manifest、库、DEX、按钮纹理、默认配置和 schema，ZIP 路径使用 `/`；manifest 使用 `minecraft_versions: ["*"]`，不再限制 Minecraft 版本。

**真机进度**：此前在 Minecraft `1.26.60.4` 上测试/反馈。用户反馈 Pojav 原生鼠标能触发攻击，但会隐藏触控按钮；合成触摸方案因会导致走路时画面乱跳已彻底删除。默认手柄 RT/R2 路径是否能在真机触发 Minecraft 攻击、以及是否保持触控按钮可见，尚待用户确认；如果不行，可在配置中打开“鼠标输入（备用）”，使用真机确认过能攻击的 Pojav 鼠标路径。其它 Minecraft 版本尚未逐一实测，但模组只依赖 LeviLauncher 的输入与 HUD 接口，不调用 Minecraft 版本特定的原生函数。

## 第三方组件

见 [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)。本项目自己的源代码采用 MIT 许可，见 [`LICENSE`](LICENSE)。
