# shotmark 项目状态

> 开工先读这个文件。它记录：项目是什么、做到哪了、下一步做什么。

## 项目

Windows 截图标注工具：截取屏幕画面、框选区域、标注后保存或复制。第一版范围和捕获/绘制方案尚未拍板，见下方「未决问题」。

- 仓库：本地已 `git init`（分支 `main`），尚未 commit / push，GitHub 地址待补
- 本地路径：`apps/shotmark/`（在 personal-project 工作区内）

## 技术栈

| 项 | 选择 |
|---|---|
| 语言 | C++20 |
| 编译器 | MSVC 19.34（VS 2022，装在 `D:\Visual studio`） |
| 构建 | CMake 4.2 + Ninja（VS 自带） |
| 依赖 | Catch2 3.16.1 amalgamated，vendor 在 `external/`；其余待定 |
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

- **M0 工程基线** ✅ 从模板复制并改名，`build.bat test` 通过（1 个占位用例）

### M1 截图闭环（正式）

范围：热键唤起（默认 `Ctrl+Alt+G`，配置文件热重载）→ GDI `BitBlt` 冻结单屏 → Direct2D 覆盖层全体变暗 → 框选（选区还原原亮度、边框、尺寸提示）→ 浮动工具条（复制到剪贴板 / 系统保存对话框存 PNG）→ 覆盖层消失；含无托盘常驻、单实例、开机自启、配置轮询。

**验收基线（用户定，按顺序逐条验收，真实桌面由用户手动看）**：

- **V1 热键唤起空窗口**：常驻进程注册热键，按下弹出一个空白窗口，什么都不执行。验证链路：单实例、消息循环、热键、窗口创建与显示。
- **V2 抓屏 + ESC 退出**：热键唤起 GDI 抓屏，Direct2D 覆盖层显示冻结画面，什么都不能做（不响应框选/无工具条），按 ESC 退出覆盖层回后台。
- **V3 框选交互**：全屏变暗（U2）、拖选后选区恢复原亮度 + 边框 + 尺寸提示；ESC 取消。
- **V4 工具条 + 输出**：框选松开后出现浮动工具条（复制 / 保存；给标注按钮留位置），复制到剪贴板、保存对话框存 PNG，动作后覆盖层消失。

V1、V2 先做；V3、V4 随后。

- **M2 标注**（后面再做全）：矩形、椭圆、箭头、画笔、文字、马赛克等，工具条已预留空间（U4）
- **M3 体验与发布** 草案：多显示器、打包发布

## 模块状态

| 模块 | 位置 | 状态 |
|---|---|---|
| version（占位） | core | 模板自带的占位，验证构建链路；有真实模块后删除 |

## 下一步

- 按验收基线走：先做 **V1 热键唤起空窗口**，再做 **V2 抓屏 + ESC 退出**，再到 V3/V4
- 动手前先和用户定这一阶段的代码分工（用户：练习项目，实现为主的部分想自己写）
- 开工第一步：删 `version` 占位（`src/core/version.cpp`、`tests/test_version.cpp`、`include/shotmark/core/version.hpp`、CMakeLists 引用），加入第一批真实模块
- 首次 `git commit` + `git push` 由用户执行，推上去后看一次 CI 是否通过

## 工作约定

- 每次协作收尾时更新本文件的「模块状态」和「下一步」
- 出现新的架构决定时，在 `DECISIONS.md` 对应分类末尾追加一条
- 提交由用户手动执行，agent 只给建议信息

## 未决问题

（之前的范围/捕获/绘制/输出/交互/DPI 问题均已拍板，见 `DECISIONS.md`；以下是还没定的）

- **覆盖层交互细节**：框选后能否重选/调整选区；工具条出现后按 Esc 是否收起；`V3/V4` 前定。
- **保存相关**：保存对话框弹出时覆盖层怎么处理（隐藏/降级，避免挡住对话框）、保存失败是否提示；`V4` 前定。（取消已定：回到工具条，见 R7）
- **标注工具清单**：M2 再定。
- **发布形态**：M3 再定。

## 踩过的坑

- 从模板复制到 `apps/shotmark/` 时，普通权限 PowerShell 对 `apps/` 新建目录被拒（工作区目录带 Deny 删除子项规则）→ 需要 `danger-full-access` 或更高权限；这是环境限制，不是项目问题（详见 `handoff/01-本机环境与权限.md` 第 6 节）
- 屏幕捕获类代码在 agent 会话里无法用 `CopyFromScreen` 截图验证（全白），捕获效果必须由用户在真实桌面验收（见 `handoff/01` 第 4 节）
