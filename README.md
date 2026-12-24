# shotmark

> Windows 截图标注工具。截取屏幕画面、框选区域、标注后保存或复制。

## 功能

（待第一版范围拍板后填写，见 `docs/STATE.md` 的「未决问题」）

## 当前范围

尚未定稿。定位是个人日常使用的截图标注工具，和 clipvault、recorder 同属一条技术线，后续共享代码（framekit）等出现两处重复再抽。

## 状态

见 `docs/STATE.md`。

## 构建

```
build.bat          构建
build.bat test     构建 + 跑测试
build.bat clean    清空 build 重新构建
```

需要 VS 2022（MSVC）、CMake 3.28+、Ninja 在 PATH。

`build.bat` 内部会调 `vcvars64.bat`，所以在任何终端里执行都行，不用先开 Developer Command Prompt。里面有本机 VS 的安装路径（`D:\Visual studio\...`），换机器要改这一行。

## 目录

```
include/shotmark/
├─ common/                通用基础：无外部依赖、多处共用的类型、工具函数
├─ core/                  核心逻辑：业务规则、算法、领域模型（不 include 平台头）
└─ platform/              平台交互：屏幕捕获、窗口、绘制（子目录按平台起名，如 win32/）

src/
├─ common/
├─ core/
├─ platform/
└─ main.cpp               程序入口

tests/                    单元测试
external/catch2/          vendor 的 Catch2（amalgamated）
docs/                     STATE.md、DECISIONS.md 等
```

## 分层约定

沿用工作区 `docs/CONVENTIONS.md`：

- `core/` 不 include 平台头（如 `windows.h`），必须能写单元测试
- `platform/` 依赖 `core/` / `common/`，反向禁止
- `common/` 无外部依赖、被多个领域共用
- 只有一种实现时不抽纯虚接口；错误用异常表达

## 发布

尚未到发布阶段。到发布时按模板 README 与工作区 `handoff/06-发布与打包.md` 的流程做（release preset + `/MT` + 手动 zip）。
