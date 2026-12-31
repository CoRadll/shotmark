# shotmark

Windows 截图标注工具：全局热键唤起，框选或点选窗口，标注后复制到剪贴板或保存为 PNG。

## 使用

- 免安装：解压 zip，双击 `shotmark.exe`。无窗口、无托盘，默认开机自启，后台常驻等热键。
- 默认热键 `Ctrl+Alt+G`，按下后整屏变暗、画面冻结。
- **选区**：拖拽自由框选；没有选区时鼠标悬停窗口会高亮，单击即可选中该窗口（拖拽仍是自由框选）。选中后可拖动、调整手柄；点选区外空白丢弃当前选区重新框选。
- **标注**：选区下方工具条提供矩形、椭圆、箭头、画笔、文字、马赛克；可选颜色、撤销（`Ctrl+Z`）；文字支持中文输入法。
- **输出**：工具条绿色勾把截图（含标注）复制到剪贴板；保存按钮弹出对话框保存为 PNG。

## 配置

`%LOCALAPPDATA%\Shotmark\config.ini`（首次运行生成，热重载）：

```ini
[shotmark]
hotkey=Ctrl+Alt+G
autostart=true
```

- `hotkey`：1–2 个修饰键（`Ctrl` / `Shift` / `Alt` / `Win`）+ 1 个主键（`A–Z`、`0–9`、`F1–F12`）；非法值回退默认并写回。
- `autostart`：默认 `true`；`false` 关闭开机自启。

## 系统要求与限制

- Windows 10/11 64 位；已静态链接 VC 运行时，不需要额外安装。
- 仅支持单显示器（主屏）；抓屏不含鼠标指针。
- HDR、受保护内容、部分独占全屏可能抓取失败或颜色不准。
- 125% / 150% 缩放未真机验证；发布包未签名，首次运行可能触发 SmartScreen 提示。

## 构建与打包

需要 VS 2022（MSVC）、CMake 3.28+、Ninja；vcvars 路径写在 `build.bat` 顶部。

```
build.bat          构建 Debug
build.bat test     构建 Debug + 跑测试
build.bat clean    清空 build 目录重新构建
package.bat        构建 Release + 跑测试 + 生成 dist\shotmark-v<版本>-win64.zip
```

`package.bat` 生成的 zip 内是 `shotmark\shotmark.exe` 和 `shotmark\README.md`。
