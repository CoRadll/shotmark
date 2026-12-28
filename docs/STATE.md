# shotmark 项目状态

> 开工先读这个文件。它记录：项目是什么、做到哪了、下一步做什么。

## 项目

Windows 截图标注工具：截取屏幕画面、框选区域、标注后保存或复制。方案已拍板（见 `DECISIONS.md`），验收基线见下方「里程碑」。

- 仓库：https://github.com/CoRadll/shotmark （基线提交 `5d10ee7` 已推送，CI 通过）
- 本地路径：`apps/shotmark/`（在 personal-project 工作区内）

## 技术栈

| 项 | 选择 |
|---|---|
| 语言 | C++20 |
| 编译器 | MSVC 19.34（VS 2022，装在 `D:\Visual studio`） |
| 构建 | CMake 4.2 + Ninja（VS 自带） |
| 依赖 | Catch2 3.16.1 amalgamated，vendor 在 `external/`；其余无（GDI/D2D/WIC 等是系统组件） |
| 平台 | 仅 Windows |

## 目录结构

```
include/shotmark/
  core/              纯逻辑，不 include 平台头
  common/            通用基础
  platform/win32/    Win32 实现（捕获、绘制）
src/
  core/              与 include 同构
  common/
  platform/win32/
tests/               单元测试
external/            vendor 的第三方源码
docs/                本目录
.github/workflows/   CI 配置
```

## 构建

```
build.bat           构建
build.bat test      构建 + 跑测试
build.bat clean     清空 build 目录重新构建
```

`build.bat` 内部会调 vcvars，所以在任何终端里执行都行。

构建目标三个：`shotmark_core`（静态库）、`shotmark`、`shotmark_tests`（可执行）。CI 每次 push 到 main 在 `windows-latest` 上构建并跑测试。

## 里程碑

- **M0 工程基线** ✅ 从模板复制并改名，`build.bat test` 通过；基线提交 `5d10ee7` 已推送，CI 通过

### M1 地基：热键 + 抓屏 + 变暗 + ESC ✅

范围：热键唤起（默认 `Ctrl+Alt+G`，配置文件热重载）+ 常驻基础设施（无托盘、单实例、开机自启、配置轮询）→ 抓屏（DXGI Desktop Duplication，失败/无新帧回退 GDI `BitBlt`）冻结单屏 → Direct2D 覆盖层显示冻结画面并整体变暗 → ESC 退出回后台。

**验收基线（用户定，真实桌面由用户手动看）**：

- **V1 热键唤起空窗口** ✅ 2026-12-28 用户在真实桌面验收通过（提交 `71bba2c feat: 热键唤起空窗口`，CI success）：常驻进程注册热键，按下弹出空白窗口；关掉空窗口（X / Alt+F4）只隐藏，进程留在后台，再按热键能再次弹出；第二个实例直接退出；退出靠任务管理器结束 `shotmark.exe`。本轮 config 用写死默认值的临时实现（不读 ini），不做轮询/自启同步。
- **V2 抓屏 + 变暗 + ESC 退出** ✅ 2026-12-29 用户真机验收通过（含 Mindustry 独占全屏：修复仅指针帧黑屏 + 显示时重新置顶后正常）：热键唤起抓屏（DXGI Desktop Duplication，GDI 回退，A4），Direct2D 覆盖层显示冻结画面并整体变暗（U2，半透明黑遮罩透明度 0.45），什么都不能做（不响应框选/无工具条），按 ESC 退出覆盖层回后台。

V1、V2 均已验收通过，**M1 完成**。地基打好，以后只管截图相关事项。

### M2 基本可用：框选 + 工具条 + 输出

- **V3 框选交互**：全屏变暗（U2）、拖选后选区恢复原亮度 + 边框 + 尺寸提示；ESC 取消。
- **V4 工具条 + 输出**：框选松开后出现浮动工具条（复制 / 保存；给标注按钮留位置），复制到剪贴板、保存对话框存 PNG，动作后覆盖层消失。

V3、V4 通过 = 基本可使用。

### M3 功能齐全：标注

原「M2 标注」平移：矩形、椭圆、箭头、画笔、文字、马赛克等，工具条已预留空间（U4）；交互细节待定。通过 = 功能齐全。

### M4 体验与发布 草案

原「M3 体验与发布」顺延：多显示器、打包发布。

## 模块状态

| 模块 | 位置 | 状态 |
|---|---|---|
| hotkey | core | 完成（用户实现）：`parseHotkey`（空白从宽删除所有空白、整体转大写、最多 2 修饰键 + 1 主键、主键 A–Z/0–9/F1–F12）与 `formatHotkey`（`Ctrl`、`Shift`、`Alt`、`Win` 固定顺序 + 主键大写，非法 vk 返回空串）。`tests/test_hotkey.cpp` 10 个用例、94 条断言全绿，含格式、固定顺序、非法 vk、往返测试 |
| singleInstance | platform/win32 | 完成：`Global\Shotmark.SingleInstance` 命名互斥体，第二个实例直接退出（R6） |
| config | platform/win32 | 完成：读 `%LOCALAPPDATA%\Shotmark\config.ini` 的 `[shotmark]` 段（缺文件生成默认、缺项/空值填默认字符串）；`Config` 两个字段都是 `std::string`，只返回原样字符串，不做合法性判断/不写回；提供只写不校验的 `writeHotkey` / `writeAutostart` |
| window | platform/win32 | 完成（V2 已验收）：覆盖层窗口改为无边框全屏置顶 `WS_POPUP` + `WS_EX_TOPMOST \| WS_EX_TOOLWINDOW`、主屏物理像素大小（0,0 起）、初始隐藏、`hbrBackground = nullptr`；类名/标题不变 |
| screenCapture | platform/win32 | 完成（V2 已验收，DXGI + GDI 回退）：`capture()` 优先 `captureWithDxgi()`（枚举适配器/主屏 output → D3D11 设备 → `DuplicateOutput` → `AcquireNextFrame(100ms)` → staging texture → Map 逐行拷贝 BGRA 到 `std::vector<unsigned char>`），失败/无新帧/非 `DXGI_FORMAT_B8G8R8A8_UNORM` 回退 `captureWithGdi()`（`BitBlt` 到 DIBSection 再拷入同一缓冲）；对外接口不变（`pixels()/pitch()/width()/height()`），只改抓屏实现（A4）；修复：跳过 `LastPresentTime == 0` 的仅指针帧（实测其纹理全黑）直到拿到真实桌面帧或超时回退 |
| overlay | platform/win32 | 完成（V2 已验收）：`Overlay` 类，`capture(hwnd)` 抓屏 + `ID2D1HwndRenderTarget`（DPI 固定 96、物理像素尺寸）+ `CreateBitmap(BGRA)`；`paint()` 画冻结图再叠 0.45 不透明度黑遮罩；`clear()` 释放位图与抓屏像素；`D2DERR_RECREATE_TARGET` 时释放设备并在下次 `WM_PAINT` 用保留像素重建；只画，不处理交互 |
| app | platform/win32 | 完成（V1 + config 轮询 + V2）：DPI 感知 → 单实例 → COM 初始化（RAII `ComGuard`）→ 建窗 → 启动读配置并 resolve（非法热键回退默认并写回；autostart 非规范值写回规范值）→ 注册热键 → 同步 Run 键 → 消息循环；`SetTimer` 每秒 `WM_TIMER → refreshConfig()`；`WM_HOTKEY`（窗口隐藏时）：`g_overlay.capture(hwnd)` 成功后 `ShowWindow + SetWindowPos(HWND_TOPMOST, SWP_NOMOVE|NOSIZE|SHOWWINDOW) + BringWindowToTop + SetForegroundWindow + SetFocus + InvalidateRect + UpdateWindow`（全屏游戏激活期间系统可能把原 topmost 窗口降级，显示时重新置顶）；`WM_PAINT`：`BeginPaint → g_overlay.paint() → EndPaint`；`WM_ERASEBKGND` 返回 1；`WM_KEYDOWN` VK_ESCAPE：`g_overlay.clear()` + `SW_HIDE`；`WM_CLOSE` 同样释放+隐藏；`WM_DESTROY` 清 overlay、注销热键、`KillTimer`、退出；渲染失败不显示窗口，注册冲突静默（D1） |
| autostart | platform/win32 | 完成：`syncAutostart(bool)` 写/删 `HKCU\...\Run` 的 `Shotmark` 值（带引号 exe 全路径），`GetModuleFileNameW` + `RegCreateKeyExW/RegSetValueExW/RegDeleteValueW`；app 启动时与值变化时调用 |
| 热键轮询热重载 | platform/win32 | 完成：`SetTimer` 1000ms；非规范/非法值由 app 写回（`hotkey` → 默认、`autostart` → `true`/`false` 规范文本）；注册失败静默（D1） |

## 下一步

- **M1 完成**，全部验收通过：V1（`71bba2c`，CI success）、V1 增量 config/热重载/自启（`c97afa7`）、V2（2026-12-29 用户验收；含 Mindustry 独占全屏通过：仅指针帧黑屏修复 + 显示时 `SetWindowPos(HWND_TOPMOST)`/`BringWindowToTop` 重新置顶）
- V2 改动尚未提交（`CMakeLists.txt`、`window.*`、`app.cpp`、新增 `screenCapture.*`、`overlay.*`、`docs/`）
- 下一步进入 **M2 的 V3 框选交互**：拖选后选区恢复原亮度 + 边框 + 尺寸提示；ESC 取消；开始前先和用户确认未决的交互细节

## 工作约定

- 每次协作收尾时更新本文件的「模块状态」和「下一步」
- 出现新的架构决定时，在 `DECISIONS.md` 对应分类末尾追加一条
- 提交由用户手动执行，agent 只给建议信息

## 未决问题

（之前的范围/捕获/绘制/输出/交互/DPI 问题均已拍板，见 `DECISIONS.md`；以下是还没定的）

- **覆盖层交互细节**：框选后能否重选/调整选区；工具条出现后按 Esc 是否收起；`V3/V4` 前定。
- **保存相关**：保存对话框弹出时覆盖层怎么处理（隐藏/降级，避免挡住对话框）、保存失败是否提示；`V4` 前定。（取消已定：回到工具条，见 R7）
- **标注工具清单**：M3 再定。
- **发布形态**：M4 再定。

## 已知限制（M1 验收时确认）

- **真独占全屏 / 受保护内容**：Mindustry 独占全屏实测已通过（DXGI 抓屏 + 显示时 `SetWindowPos(HWND_TOPMOST)` 重新置顶）；但普通 topmost 覆盖层无法覆盖某些真独占全屏游戏或受保护内容（DWM 不合成），遇到时需把游戏切到无边框/窗口化全屏（A4 代价）
- **HDR / 非 BGRA**：DXGI 只处理 `DXGI_FORMAT_B8G8R8A8_UNORM`；其它格式（如 HDR `R10G10B10A2_UNORM`）回退 GDI，可能拿到旧帧或颜色不准
- **单屏 / 多显示器 / 旋转屏**：只支持主屏单屏（U5），多屏负坐标、副屏、旋转屏未处理；Per-Monitor V2 感知下 125%/150% 缩放按物理像素绘制，未真机验证
- **DXGI 失败回退**：`AcquireNextFrame` 100ms 无新帧（静态桌面）、`DXGI_ERROR_ACCESS_LOST`（全屏切换/改分辨率）、初始化失败 → 直接回退 GDI，未做重新初始化重试
- **GDI 回退的局限**：独占全屏或无 DWM 合成时 GDI `BitBlt` 可能拿旧帧/黑图（这正是引入 DXGI 的原因）；回退路径只保证桌面/普通窗口
- **仅指针帧**：DXGI 首帧常是 `LastPresentTime == 0` 的仅指针帧（纹理全黑），已循环跳过直到拿到真实桌面帧或超时回退
- **无鼠标指针**：抓屏不含鼠标指针（U2 决定）
- **每次热键重建 D3D11 设备 + `DuplicateOutput`**，耗时未精细测；目前只在用户的 GTX 1650 Ti / 1920×1080 / Win11 上验收

## 踩过的坑

- 从模板复制到 `apps/shotmark/` 时，普通权限 PowerShell 对 `apps/` 新建目录被拒（工作区目录带 Deny 删除子项规则）→ 需要 `danger-full-access` 或更高权限；这是环境限制，不是项目问题（详见 `handoff/01-本机环境与权限.md` 第 6 节）
- 屏幕捕获类代码在 agent 会话里无法用 `CopyFromScreen` 截图验证（全白），捕获效果必须由用户在真实桌面验收（见 `handoff/01` 第 4 节）
