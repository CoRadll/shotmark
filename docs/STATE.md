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

- **V3 框选交互** ✅ 2026-12-30 用户真机验收通过：全屏变暗（U2）、拖选后选区恢复原亮度 + 1px 亮色边框 + 8 个手柄 + 尺寸提示（`宽 × 高`，左上角外侧；落定后白底圆角框黑字，拖拽/移动/调整过程中维持深色底白字）；ESC/右键取消；支持选区拖动、8 向调整（拖过对边夹到最小 3×3 不翻转、整块限制在屏幕内）、点空白重新框选、反向拖与拖出屏幕裁剪；拖动/调整时隐藏工具条、松开重定位留给 V4。交互与几何规则见 `DECISIONS.md` 的 A5/U7/U8。
- **V4 工具条 + 输出** ✅ 2026-12-30 用户真机验收通过（随后只调整了图标顺序为从右向左）：框选松开后出现浮动工具条（右对齐选区右边缘向左延伸、越界顶左/顶底；从右向左依次为复制=绿色勾、保存=白色向下箭头进托盘、分隔线 + 标注预留空白，见 U9）；复制：裁切选区 → `CF_DIBV5`+`CF_DIB` 写剪贴板（alpha 255，`OpenClipboard` 重试 5×20ms）→ 成功即清空隐藏；失败 MessageBox、覆盖层保持原状；保存：裁切 → 先清空隐藏退出截图（R7）→ `IFileSaveDialog`（默认 `shotmark-yyyyMMdd-HHmmss.png`、起始图片文件夹、仅 PNG）→ WIC 编码写 PNG；取消/失败都留后台，失败 MessageBox（R9）。

V3、V4 均通过，**M2 完成**（基本可使用）。

### M3 功能齐全：标注

原「M2 标注」平移：矩形、椭圆、箭头、画笔、文字、马赛克等，工具条已预留空间（U4）；交互细节待定。通过 = 功能齐全。

### M4 体验：点选窗口自动生成选区

范围（2027-01-01 用户定）：**只做点选窗口自动生成选区**（U10 落地）；多屏不做，打包发布不在本轮范围。

- **V7 点选窗口自动生成选区** ✅ 2027-01-01 用户真机验收通过：无选区空闲态鼠标悬停窗口 → 窗口内恢复原亮度 + 1px 亮蓝边框（无手柄/尺寸提示/工具条，光标保持十字）；单击（松开时 `<3×3`，沿用现有判定）→ 选中按下点所在的候选窗口作为选区，进入正常选区流程；拖出 ≥3×3 仍是自由框选；桌面/任务栏/本进程/不可见/最小化/cloaked/tool window 不算候选，无候选时维持原行为（单击不留选区）。**自动生成选区只在无选区空闲态触发**：已有选区时点外部空白（含另一个窗口）丢弃旧选区、不自动选中窗口，仍可拖拽重新框选。过滤与边界规则见 U12。

V7 通过，**M4 完成**（范围仅限点选窗口自动生成选区；多屏不做，打包发布未纳入）。预留的「选中窗口前置」经讨论未采纳（覆盖层冻结画面下看不到效果，且激活会抢焦点）。

### 打包发布

- **发布 v0.1.0** ✅（2027-01-01）：用户定发布形态 = zip 装 exe + 必要文档（DECISIONS B3）。新增 `release` 预设、MSVC 静态运行时（CMakeLists）、`package.bat`（Release 构建 + 跑测试 + 暂存 exe/README + 压缩）；README 精简为使用说明 + 构建/打包说明（去掉指向 STATE/DECISIONS 的链接）。产物 `dist/shotmark-v0.1.0-win64.zip`（125,664 字节，包内 `shotmark\shotmark.exe` 237,568 字节 + `shotmark\README.md`）；`dumpbin /dependents` 确认 exe 只依赖系统 DLL（USER32/GDI32/SHELL32/ole32/ADVAPI32/d2d1/DWrite/d3d11/dxgi/dwmapi/KERNEL32，无 VCRUNTIME/msvcp）；Release 测试与 Debug `build.bat test` 均全绿（451 断言/45 用例）。

## 模块状态

| 模块 | 位置 | 状态 |
|---|---|---|
| hotkey | core | 完成（用户实现）：`parseHotkey`（空白从宽删除所有空白、整体转大写、最多 2 修饰键 + 1 主键、主键 A–Z/0–9/F1–F12）与 `formatHotkey`（`Ctrl`、`Shift`、`Alt`、`Win` 固定顺序 + 主键大写，非法 vk 返回空串）。`tests/test_hotkey.cpp` 10 个用例、94 条断言全绿，含格式、固定顺序、非法 vk、往返测试 |
| selection | core | 完成（V3 已验收；用户实现，AI 补 `hitTestSelection`/`resizeSelection` 与测试）：`Point`/`Rect`（半开区间，含端点像素 `right/bottom = max+1`）/`HitTarget`/`kMinSelectionSize=3`；六个纯函数 `normalizeRect`（不夹屏幕）、`clampRect`（四边夹到 `[0,W]×[0,H]`，可能零宽）、`isValidSelection`（宽高 ≥3）、`hitTestSelection`（角→边→半开内部→None，容差由调用方传）、`moveSelection`（整块留屏内、宽高不变）、`resizeSelection`（右/下取 `p+1`，左/上取 `p`，屏幕+最小 3×3，拖过对边不翻转，Inside/None 原样返回）；`tests/test_selection.cpp` 10 组用例全绿 |
| imageCrop | core | 完成（V4-1，用户实现 `cropSelection`，AI 写 `imageCrop.hpp` + `tests/test_imageCrop.cpp` 6 组用例）：`ImageView`（32 位 BGRA top-down + width/height/pitch）与 `CroppedImage`（紧密排列）；`cropSelection(source, selection)` 校验指针/宽高/pitch/选区范围与空反向矩形后逐行 `memcpy`、跳过源图行尾填充；非法参数返回空图，不检查最小尺寸、不改字节（含 alpha 原样）；`tests/test_imageCrop.cpp` 6 组用例全绿（全项目 218 断言/26 用例） |
| singleInstance | platform/win32 | 完成：`Global\Shotmark.SingleInstance` 命名互斥体，第二个实例直接退出（R6） |
| config | platform/win32 | 完成：读 `%LOCALAPPDATA%\Shotmark\config.ini` 的 `[shotmark]` 段（缺文件生成默认、缺项/空值填默认字符串）；`Config` 两个字段都是 `std::string`，只返回原样字符串，不做合法性判断/不写回；提供只写不校验的 `writeHotkey` / `writeAutostart` |
| window | platform/win32 | 完成（V2 已验收）：覆盖层窗口改为无边框全屏置顶 `WS_POPUP` + `WS_EX_TOPMOST \| WS_EX_TOOLWINDOW`、主屏物理像素大小（0,0 起）、初始隐藏、`hbrBackground = nullptr`；类名/标题不变 |
| screenCapture | platform/win32 | 完成（V2 已验收，DXGI + GDI 回退）：`capture()` 优先 `captureWithDxgi()`（枚举适配器/主屏 output → D3D11 设备 → `DuplicateOutput` → `AcquireNextFrame(100ms)` → staging texture → Map 逐行拷贝 BGRA 到 `std::vector<unsigned char>`），失败/无新帧/非 `DXGI_FORMAT_B8G8R8A8_UNORM` 回退 `captureWithGdi()`（`BitBlt` 到 DIBSection 再拷入同一缓冲）；对外接口不变（`pixels()/pitch()/width()/height()`），只改抓屏实现（A4）；修复：跳过 `LastPresentTime == 0` 的仅指针帧（实测其纹理全黑）直到拿到真实桌面帧或超时回退 |
| overlay | platform/win32 | 完成（V2 + V3 已验收）：`capture(hwnd)` 抓屏 + `ID2D1HwndRenderTarget`（DPI 固定 96、物理像素尺寸）+ `CreateBitmap(BGRA)`；整体 0.45 黑遮罩；V3 交互状态（`DragMode::None/Selecting/Moving/Resizing` + `hasSelection_`）：按下时先 `hitTestSelection`（容差 6px）分派内部移动 / 边角调整（按下时锁定 handle，用按下时原始选区计算）/ 空白重新框选（反向拖归一化 + `clampRect`，松开时 `<3×3` 判无效丢弃）；拖动/调整期间不显示手柄，松开后显示 8 个白色手柄；绘制选区内裁剪重画原图恢复亮度、1px 亮蓝边框、DirectWrite 尺寸提示（左上角外侧深色底白字，放不下移到选区内左上）；`cursorAt()` 按边/角/内部/空白返回系统调整光标/移动光标/十字；`D2DERR_RECREATE_TARGET` 仍重建；视觉/命中参数集中在 `overlay.cpp` 顶部常量；`hasSelection()/selection()` 留给 V4 输出 |
| overlay（V4 增量，已验收） | platform/win32 | 工具条自绘：`computeToolbar` 按 U9 定位（`x=clamp(right-条宽,0,屏宽-条宽)`、`y=clamp(bottom+8,0,屏高-条高)`），条宽 237（两个 28px 按钮 + 分隔线 + 156px 标注预留区）、高 36；**图标从右向左排：最右复制=绿色勾，往左保存=白色向下箭头进托盘，再往左分隔线 + 标注预留空白**；按钮悬停高亮；`onMouseDown` 返回 `ToolbarAction::Copy/Save`（点在工具条非按钮区域吞掉不处理）；`onMouseMove` 返回是否需要重绘（拖拽更新选区 / 空闲更新悬停）；`isInteracting()`；`cropSelection()` 把 `capture_` 像素按 `selection_` 交给 `core::cropSelection`；工具条只在 `hasSelection_ && mode_==None` 时显示，拖拽中隐藏、松开重定位；光标在工具条按钮上为手形、条上为箭头 |
| clipboard | platform/win32 | 完成（V4 已验收）：`writeImageToClipboard(owner, image, error)`；把裁好的 BGRA 图构造成自底向上 32 位 DIB：`CF_DIBV5`（`BITMAPV5HEADER`，`BI_BITFIELDS`，BGRA masks，`LCS_WINDOWS_COLOR_SPACE`）+ `CF_DIB`（`BITMAPINFOHEADER`，`BI_RGB`）；像素逐行倒序拷贝、alpha 置 255；`OpenClipboard` 失败重试 5 次×20ms，仍失败填 error；`SetClipboardData` 成功后所有权归系统不再 `GlobalFree`，失败路径释放 `HGLOBAL` |
| pngEncoder | platform/win32 | 完成（V4 已验收）：`savePng(path, image, error)`；WIC：`CoCreateInstance(CLSID_WICImagingFactory)` → `CreateBitmapFromMemory(32bppBGRA)`（alpha 统一置 255）→ `IWICStream::InitializeFromFilename(GENERIC_WRITE)` → `CreateEncoder(GUID_ContainerFormatPng)` → `CreateNewFrame`/`Initialize`/`SetSize`/`SetPixelFormat`/`WriteSource`/`Commit`；ComPtr 管生命周期，失败把 HRESULT 写进 error |
| saveDialog | platform/win32 | 完成（V4 已验收）：`choosePngSavePath(owner, path, canceled, error)`；`IFileSaveDialog`：仅 `PNG 图片 (*.png)` 过滤、默认扩展 `png`、标题「保存截图」、默认名 `shotmark-yyyyMMdd-HHmmss.png`、起始 `FOLDERID_Pictures`；`ERROR_CANCELLED` → `canceled=true`，其余失败填 error |
| app（V4 增量，已验收） | platform/win32 | `performCopy(hwnd)`：`g_overlay.cropSelection()` → `writeImageToClipboard` → 成功 `cancelOverlay`（清空隐藏）；失败 `MessageBox` 且覆盖层不动。`performSave(hwnd)`：先裁出 `CroppedImage` → `cancelOverlay` 退出截图 → `choosePngSavePath`（取消直接留后台）→ `savePng`（失败 MessageBox）。`WM_LBUTTONDOWN` 先看 `onMouseDown` 返回的 `ToolbarAction`（Copy/Save 触发对应流程），不是按钮且 `isInteracting()` 才 `SetCapture`；`WM_MOUSEMOVE` 只要 `onMouseMove` 返回 true 就 `InvalidateRect`（悬停工具条按钮也会重绘） |
| autostart | platform/win32 | 完成：`syncAutostart(bool)` 写/删 `HKCU\...\Run` 的 `Shotmark` 值（带引号 exe 全路径），`GetModuleFileNameW` + `RegCreateKeyExW/RegSetValueExW/RegDeleteValueW`；app 启动时与值变化时调用 |
| 热键轮询热重载 | platform/win32 | 完成：`SetTimer` 1000ms；非规范/非法值由 app 写回（`hotkey` → 默认、`autostart` → `true`/`false` 规范文本）；注册失败静默（D1） |
| annotation | core | 完成（M3 第 1 步，AI）：`Annotation`（六种类型、颜色、原始几何）、`AnnotationList`（`add`/`undo`/`clear`/`items`/`translateAll` 等）、调色板 6 色常量、`clampRectToSelection`/`normalizeAndClampRect`/`clampPointToSelection`/`normalizeNewlines`；`tests/test_annotation.cpp` 的 `[annotation]` 8 用例 86 断言全绿 |
| arrow | core | 完成（M3 第 1 步，用户实现）：`arrowHeadPoints(tip, tail, headLength, headWidth)` 返回两翼点（顺序无关）；零长度/非正参数返回空，短箭头头长收缩到 `min(headLength, L)`，翼点 `std::lround` 取整；`[arrow]` 4 用例 9 断言全绿 |
| mosaic | core | 完成（M3 第 1 步，用户实现）：`pixelateRegion(image, region, blockSize)` 校验空图/宽高<=0/blockSize<=0/空 region，把 region 裁剪到图像范围后按 `blockSize×blockSize` 分块（块从裁剪后区域左上角对齐、不跨区域边界），每块 B/G/R/A 四通道分别整数平均（向下取整）后写回；内部 `pixelateBlock` 辅助函数；`[mosaic]` 7 用例 138 断言全绿 |
| annotationRenderer | platform/win32 | 完成（M3 第 2 步，AI）：`drawAnnotations(target, annotations, source)` 把六种标注按顺序画到任意 D2D 渲染目标；固定视觉参数常量放在 `annotationRenderer.hpp`（线宽 3、字号 20 微软雅黑、箭头 headLength/headWidth 12/12、马赛克块 12）；矩形/椭圆描边、箭头（`arrowHeadPoints` 翼点 + 实心三角）、画笔（折线/单点，圆头圆角）、文字（DirectWrite、不自动换行，资源失败跳过文字）、马赛克（`cropSelection` 取整屏原图区域 → 副本 `pixelateRegion` → 位图画回）；不修改冻结原图 |
| overlay（M3 第 2 步增量） | platform/win32 | `cropSelection()` 改为输出合成：WIC 位图渲染目标（`32bppPBGRA`，96 DPI）+ 整屏原图位图 + `drawAnnotations`，变换平移 `-selection.left/-selection.top` 后按选区尺寸拷出像素 → 复制/保存自动带标注；`paint()` 在选区裁剪内、恢复原图后调用 `drawAnnotations`；新增成员 `AnnotationList annotations_`，`capture()`/`clear()` 时清空 |
| overlay（M3 第 3 步工具条绘制） | platform/win32 | 已完成绘制、**尚未接线**（历史记录）：工具条 4 组 13 按钮、宽 427——从左到右 `复制/保存 | 颜色/撤销/录像（占位置灰不响应） | 马赛克、文字、画笔、箭头、椭圆、矩形 | 垃圾桶/红叉（叉叉最外侧）`；默认在选区左下角向右延伸（`x=clamp(selection.left,0,屏宽-条宽)`，`y` 同原逻辑）；图标全部自绘（垃圾桶灰、红叉红、工具/撤销白、录像固定灰、颜色块为当前色带浅色描边）；`currentColor_ = kPaletteWhite`（`Annotation` 默认色也改为白） |
| overlay（M3 第 3 步接线） | platform/win32 | 完成（V5 2026-12-31 用户真机验收通过）：12 按钮全部命中/悬停；撤销按钮（空列表置灰不响应）+ `Ctrl+Z`（`undoAnnotation`）；颜色按钮弹出 6 色调色板（红/黄/绿/蓝/白/黑，当前色蓝框，点色块选色收起，点条外先收再处理点击，上/下边界 clamp）；垃圾桶清空标注（空列表置灰不响应）；红叉返回 `ToolbarAction::Close` 由 app 隐藏退出；六工具按钮点击激活/再点取消（激活蓝底）；矩形/椭圆/箭头/画笔拖拽实时预览（`DragMode::Drawing` + `preview_`，预览不入列表），落定入 `AnnotationList`（矩形/椭圆 <3×3 丢弃、箭头长度 <3px 丢弃、画笔可单击成点），限制在选区内；工具激活时手柄/边框仍可调选区、点选区外空白取消工具激活（不重新框选）；空闲时保持原选区行为，点空白重新框选会清空旧标注/工具状态；选区整体移动时 `annotations_.translateAll`（按实际夹紧后位移）；文字/马赛克按钮可激活但画布拖拽留第 4 步；`paint()` 用 `annotations_ + preview_` 绘制 |
| windowPicker | platform/win32 | 完成（V7 2027-01-01 验收通过）：`windowRectAt(screenPoint)` 按 Z 序 `EnumWindows` 找第一个「候选 + 视觉边界含该点」的顶层窗口，返回 `DWMWA_EXTENDED_FRAME_BOUNDS`（拿不到退回 `GetWindowRect`，要求正尺寸）；过滤本进程窗口、不可见、最小化、`DWMWA_CLOAKED != 0`、`WS_EX_TOOLWINDOW`、桌面/任务栏类名（`Progman`/`WorkerW`/`Shell_TrayWnd`/`Shell_SecondaryTrayWnd`）；返回原始屏幕矩形，裁剪与有效性校验由调用方做 |
| overlay（M4 增量） | platform/win32 | 完成（V7 2027-01-01 验收通过）：无选区空闲态 `onMouseMove` 调 `updateHoverWindow(p)`（候选 `clampRect` 到屏幕 + `isValidSelection`，变化才重绘）；`paint()` 悬停高亮 = 候选矩形内重画冻结原图恢复亮度 + `kBorderColor` 1px 边框，不画手柄/尺寸提示/工具条；`onMouseDown` 进入 `Selecting` 时清悬停态，**仅当进入时无选区**才记下按下点候选窗口（`hasPressWindow_`/`pressWindow_`），已有选区时点外部空白不记候选；`onMouseUp` 沿用现有 `<3×3` 视为点击——有按下时候选就把候选作为 `selection_` 置 `hasSelection_=true`（走正常选区流程），无候选照旧丢弃；拖出 ≥3×3 仍是自由框选；光标不变（十字）；`resetInteraction` 清候选状态 |
| release 打包 | 根目录/CMake | 完成（2027-01-01）：`CMakePresets.json` 加 `release` 预设；`CMakeLists.txt` 设 `CMAKE_MSVC_RUNTIME_LIBRARY` 静态（Release /MT、Debug /MTd）；`package.bat` 一键 Release 构建+测试+暂存+zip（版本号 0.1.0 写在脚本顶部）；产物 `dist/shotmark-v0.1.0-win64.zip`（`shotmark\shotmark.exe` + `shotmark\README.md`）；已核对 exe 仅依赖系统 DLL；`dist/` 已加入 `.gitignore` |
| overlay（M3 第 4 步文字+马赛克） | platform/win32 | 完成（V6 2026-12-31 用户真机验收通过）：文字：工具激活后选区内点击 → `startTextInput` 创建无边框内嵌多行 EDIT 子窗口（微软雅黑 20px、`ES_WANTRETURN`/`ES_AUTOHSCROLL`，支持中文 IME）；透明背景：进入输入时把冻结原图对应区域复制成独立的 32 位 DIB，子类 `WM_ERASEBKGND` 跳过、`WM_PAINT` 用 `BitBlt` 以 (0,0) 起原位贴回背景，父窗口 `WM_CTLCOLOREDIT` 返回 `HOLLOW_BRUSH` + `TRANSPARENT`、文字用当前标注色（`handleCtlColorEdit`），输入框限制在选区内；`cancelActiveTool()`：工具激活时 ESC 取消激活（同时取消进行中的绘制/丢弃未提交文字，不退出截图），无激活工具时 ESC 仍退出，红叉始终退出；文字输入中点击空白提交并消费点击、点击工具条提交后继续执行该按钮；`finishTextInput` 用 `GetWindowTextW` + `normalizeNewlines`，非空即入列表（`anchor`=点击点、`color`=进入时当前色），空文本不入列表；清空/取消时销毁不提交（`clear()` 先销毁子窗口再释放抓屏像素）。马赛克：`ToolbarAction::Mosaic` 归入绘图工具，选区内拖拽走 `DragMode::Drawing` 的预览（`drawAnnotations` 已有马赛克分支），松开 ≥3×3 落定入列表。文字/马赛克支持撤销/清空/选区移动同步与输出合成；工具条 `颜色、撤销、录像（占位置灰不响应）` 已按 V6 后需求更新（宽 427，4 组 13 按钮） |

## 下一步

- **M1 完成**，全部验收通过：V1（`71bba2c`，CI success）、V1 增量 config/热重载/自启（`c97afa7`）、V2（2026-12-29 用户验收；含 Mindustry 独占全屏通过：仅指针帧黑屏修复 + 显示时 `SetWindowPos(HWND_TOPMOST)`/`BringWindowToTop` 重新置顶）
- V2 已提交 `6e07fea feat: 完成抓屏冻结与全屏变暗覆盖层`；之后的 DECISIONS/STATE 文档改动与 V3/V4 代码（selection、imageCrop、overlay、app、clipboard、pngEncoder、saveDialog、CMake、测试）由用户提交
- **M2 基本可用完成**：V3（2026-12-30 验收）、V4（2026-12-30 验收，图标顺序已调整为从右向左）均通过；当时 `build.bat test` 全绿（218 断言/26 用例）。
- **M3 方案已定**（2026-12-30，见 U11 / A7 / R10）：六种工具（矩形、椭圆、箭头、画笔、文字、马赛克）+ 弹出式 6 色调色板（默认白）+ 工具条撤销按钮与 `Ctrl+Z`（多步撤销，不做重做）+ 固定线宽/字号/箭头/马赛克参数；文字 Enter 换行、点空白完成；复制/保存用 WIC 渲染目标合成全部标注。选区整体移动时标注同步平移（绝对坐标 + `translateAll`），调整选区大小时不缩放、超出部分裁剪。
- **M3 第 1 步完成**（2026-12-31）：core 标注模型/列表/几何辅助（AI）+ `arrowHeadPoints`、`pixelateRegion`（用户实现）全部就绪，`build.bat test` 全绿（45 用例 451 断言：`[annotation]` 8 用例 86 断言、`[arrow]` 4 用例 9 断言、`[mosaic]` 7 用例 138 断言 + 原有测试）。下一步做第 2 步：标注绘制（共享 D2D 绘制函数）+ WIC 位图渲染目标输出合成。
- **M3 第 2 步完成**（2026-12-31）：新增 `annotationRenderer`（共享 D2D 标注绘制，六种类型），overlay 屏幕侧接入 + `cropSelection()` 改走 WIC 位图渲染目标合成；`build.bat test` 全绿（45 用例 451 断言）。本步没有交互入口、看不到画面上的标注，真机验收留到 V5；建议先热键→框选→复制/保存冒烟一次，确认旧输出经新合成路径仍正常。下一步第 3 步：工具条改造（六工具 + 撤销 + 颜色按钮 + 弹出调色板）、工具激活/取消、拖拽绘制状态机（矩形/椭圆/箭头/画笔）、撤销按钮 + `Ctrl+Z`、选区移动时 `translateAll`、V5 真机验收。
- **M3 第 3 步进行中**（2026-12-31）：工具条绘制已扩展为 12 个按钮（新增垃圾桶、红叉；含六工具、撤销、颜色块），构建通过、测试全绿（45 用例 451 断言）。**只有绘制、未接线**：下一步是按钮命中/悬停、工具激活/取消、四种图形拖拽预览与落定、撤销按钮 + `Ctrl+Z`、垃圾桶清空标注、红叉退出、调色板弹出条、选区移动时 `translateAll`，然后 V5 真机验收。
- **M3 第 3 步完成（V5 2026-12-31 验收通过）**：工具条全部按钮已接线（复制/保存照旧走 app；撤销/清空/红叉/调色板/工具切换/四种图形拖拽预览与落定/选区移动同步/`Ctrl+Z`；无标注时撤销、垃圾桶均置灰不响应；工具激活时点选区外空白取消激活不重新框选）；文字、马赛克按钮可激活但画布拖拽留第 4 步。`build.bat test` 全绿（45 用例 451 断言）。**下一步第 4 步**：文字输入（点击进入、中文 IME、Enter 换行、点空白完成、完成后入列表）+ 马赛克拖拽（选区内拖拽实时像素化预览、松开落定）+ 撤销/复制/保存对文字与马赛克的联动，然后 V6 真机验收。
- **M3 第 4 步完成（V6 2026-12-31 验收通过）**：文字输入（内嵌透明 EDIT 子窗口、中文 IME、Enter 换行、点空白/工具条点击提交、空文本不入列表）+ 马赛克拖拽实时预览与落定 + 透明输入框（BitBlt 冻结原图 DIB 背景）+ ESC 工具激活时取消激活 + 工具条录像置灰占位，全部真机验收通过；`build.bat test` 全绿（45 用例 451 断言）。
- **M3 已收尾**：用户已提交 `81ebfd6 feat: 完成 M3 标注功能`；`DECISIONS.md` 的 A8（不重构 overlay）在工作区未提交（随 M4 代码一起提交即可），并在 A8 补记了 U12 使「M4 不改 overlay」前提作废。
- **M4 完成（只做窗口点选）**（2027-01-01）：用户定 M4 只做点选窗口自动生成选区，多屏不做、发布不在本轮范围；**V7 2027-01-01 用户真机验收通过**。实现：`windowPicker`（Z 序枚举/过滤/DWM 视觉边界）+ overlay 悬停高亮与 3×3 点击判定选窗口（见 U12）。`build.bat test` 全绿（45 用例 451 断言，clean 全量重编）。构建过程中结束过占着 exe 的旧实例（PID 16044、13700）。
- **发布 v0.1.0 打包完成**（2027-01-01）：按 B3 用 zip 装 exe + `README.md`；`package.bat` 生成 `dist/shotmark-v0.1.0-win64.zip`；Release 与 Debug 测试均全绿（451 断言/45 用例）；静态运行时已核对无 VC DLL 依赖；打包前结束了占着 exe 的旧实例（PID 3020）。v0.1.0 已发布，当前没有进行中的步骤；后续可选：给 tag 加 CI 发布流程、多屏、HDR 等。

## 工作约定

- 每次协作收尾时更新本文件的「模块状态」和「下一步」
- 出现新的架构决定时，在 `DECISIONS.md` 对应分类末尾追加一条
- 提交由用户手动执行，agent 只给建议信息

## 未决问题

（之前的范围/捕获/绘制/输出/交互/DPI 问题均已拍板，见 `DECISIONS.md`；以下是还没定的）

（暂无。发布形态已按 B3 定为 zip 绿色包：Release + 静态 CRT，仅 `shotmark.exe` 与 `README.md`；多屏不做。）

## 已知限制（M1 验收时确认）

- **真独占全屏 / 受保护内容**：Mindustry 独占全屏实测已通过（DXGI 抓屏 + 显示时 `SetWindowPos(HWND_TOPMOST)` 重新置顶）；但普通 topmost 覆盖层无法覆盖某些真独占全屏游戏或受保护内容（DWM 不合成），遇到时需把游戏切到无边框/窗口化全屏（A4 代价）
- **HDR / 非 BGRA**：DXGI 只处理 `DXGI_FORMAT_B8G8R8A8_UNORM`；其它格式（如 HDR `R10G10B10A2_UNORM`）回退 GDI，可能拿到旧帧或颜色不准
- **单屏 / 多显示器 / 旋转屏**：只支持主屏单屏（U5），多屏负坐标、副屏、旋转屏未处理；Per-Monitor V2 感知下 125%/150% 缩放按物理像素绘制，未真机验证
- **DXGI 失败回退**：`AcquireNextFrame` 100ms 无新帧（静态桌面）、`DXGI_ERROR_ACCESS_LOST`（全屏切换/改分辨率）、初始化失败 → 直接回退 GDI，未做重新初始化重试
- **GDI 回退的局限**：独占全屏或无 DWM 合成时 GDI `BitBlt` 可能拿旧帧/黑图（这正是引入 DXGI 的原因）；回退路径只保证桌面/普通窗口
- **仅指针帧**：DXGI 首帧常是 `LastPresentTime == 0` 的仅指针帧（纹理全黑），已循环跳过直到拿到真实桌面帧或超时回退
- **无鼠标指针**：抓屏不含鼠标指针（U2 决定）
- **每次热键重建 D3D11 设备 + `DuplicateOutput`**，耗时未精细测；目前只在用户的 GTX 1650 Ti / 1920×1080 / Win11 上验收
- **极小选区的拖动**：3×3 选区小于手柄命中带（容差 6px 向两侧延伸），整个选区都会被判为边/角，内部拖动实际命中手柄；属于极端选区，正常尺寸不受影响
- **选区视觉为默认值**：边框颜色/线宽、手柄大小、尺寸提示字号与位置、遮罩浓度集中在 `overlay.cpp` 顶部常量，等实际使用后按手感微调
- **发布包未签名**：首次运行可能触发 Windows SmartScreen 提示

## 踩过的坑

- 从模板复制到 `apps/shotmark/` 时，普通权限 PowerShell 对 `apps/` 新建目录被拒（工作区目录带 Deny 删除子项规则）→ 需要 `danger-full-access` 或更高权限；这是环境限制，不是项目问题（详见 `handoff/01-本机环境与权限.md` 第 6 节）
- 屏幕捕获类代码在 agent 会话里无法用 `CopyFromScreen` 截图验证（全白），捕获效果必须由用户在真实桌面验收（见 `handoff/01` 第 4 节）
- **改了头文件后只重编改到的 .cpp 会踩内存**：本机中文 MSVC 输出 `注意: 包含文件:`，Ninja 不跟踪头文件依赖；给 `overlay.hpp` 加成员（`annotations_`、`currentColor_`）后，只有 `overlay.cpp` 被重编、`app.cpp` 仍是旧 `Overlay` 布局，`g_overlay` 实际变小 → 按热键后访问冲突（`0xc0000005`，落在 STL `_Orphan_all_unlocked_v3`/`exchange<_Iterator_base12*>`）。**改头文件后必须强制重编全部源文件或 `build.bat clean`**（2026-12-31 已发生一次，重编全部 .cpp 后解决）；根治可参考 `docs/TODO.md` 的 VSLANG 1033 方案
