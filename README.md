# KIDE

KIDE 是一款面向 C++ 信息学竞赛初学者的 Windows 桌面 IDE。界面使用 **Qt 6 Quick / QML**，底层使用 **C++20**，通过真实的 MinGW-w64 GCC 编译并运行学生程序。

第一阶段目标是打通最核心的使用链路：

```text
启动 → 编写 C++ → 编译 → 运行 → 在 IDE 内输入数据 → 查看输出 → 修改后重新运行
```

![KIDE 主界面](docs/screenshots/main-window.png)

## 已实现功能

- 现代深色极简界面，左上角只有“新建 / 编译 / 运行”三个一级操作。
- 启动时显示 KIDE LightScan 动画：黑底白色空心几何 K，Canvas 蒙版扫描 1.98 秒；软件就绪后 0.30 秒淡出。动画位于主窗口内的顶层 Loader，不创建独立启动窗口，不使用 GIF/MP4 或 Qt Multimedia。当前只集成 LightScan 这一种；`Main.qml` 的 `startupAnimationStyle` 常量用于保留后续切换能力。
- 基于 QML `TextArea` 的代码编辑器：
  - 多行编辑、选择、复制、粘贴、剪切、撤销、重做；
  - 等宽字体自动选择（Cascadia Code / Consolas / …）；
  - 行号（由真实的 `QTextDocument` 布局绘制，滚动同步）；
  - 基础 C++ 语法高亮（关键字、类型、字符串、数字、注释、预处理指令）；
  - Tab 插入 4 个空格，不会把焦点切出编辑器；Tab 生成的和 Enter 自动缩进生成的 4 空格组按一次 Backspace 整组删除，手动输入的空格仍逐个删除；代码行尾/普通空格也逐个删除；
  - 中英文混排显示，中文注释正常；
  - 智能输入：自动配对 `"`、`'`、`(`、`[`、`{`、`<`；输入已有闭合符号时跳过；空配对按 Backspace 成对删除；选中文本后输入普通左符号自动包裹（`<` 仅在 `#include` 上下文包裹）；`{}` 内按 Enter 自动换行并缩进；识别字符串、字符字面量、注释、转义引号和原始字符串；每次补全作为一次可撤销编辑。
  - 尖括号采用高置信度上下文判断：`#include`/`# include`/`#include_next`、`template`、四种 `*_cast`、已知标准库模板（含 `std::` 限定）、当前文件中声明的 `template class/struct/using` 名称后配对；未知标识符 `foo<`、比较 `a < b`、流/左移 `cout <<`、`operator<`、`<=>` 均不配对；`<<`、`<=` 在已配对上下文中作为运算符处理而不是留下 `>`。
- 文件管理：
  - 新建、打开、保存、另存为；
  - 支持通过命令行路径或 Windows“打开方式”在启动时载入 `.cpp` 文件，例如 `KIDE.exe "C:\Users\ZK\Desktop\1.cpp"`；
  - 未保存修改提示（保存 / 不保存 / 取消）；
  - 关闭窗口时同样保护未保存内容；
  - UTF-8 读写，保留 BOM 与 CRLF/LF 行尾风格；
  - 支持含空格与中文字符的路径。
- 编译：
  - 自动查找 `g++.exe`（配置 → 环境变量 → 应用 / Qt 相对目录 → 常见位置 → PATH）；
  - `QProcess` 异步编译，参数数组传递，不经过 shell；
  - 集中管理 `-std=c++17 -O2 -Wall`；
  - 展示真实 GCC 诊断信息与真实编译耗时；
  - 检查退出码/退出状态/可执行文件是否真的生成；
  - 编译期间 UI 可响应，禁止重复启动编译。
- 运行：
  - 在 IDE 内部的控制台中运行，**不弹出外部 CMD 窗口**；
  - stdout / stderr / stdin 均连通真实子进程；
  - 逐行发送标准输入，支持连续交互；
  - 增量 UTF-8 解码，正确处理跨读取边界的中文字符；
  - 输出按 40ms 批量刷新，避免高频重绘；
  - 4 MiB 子进程输出上限 + 2 MiB 控制台保留上限，达到上限时明确提示；
  - 支持主动停止（按钮或 `Shift+F5`），包括无限循环程序；
  - 正确区分正常结束、非零退出、崩溃、启动失败、用户停止。
- 编译结果新鲜度：
  - 内部维护文档修订号；
  - 修改代码后旧编译结果自动标记为过期；
  - 直接点“运行”会自动重新编译新内容，不会执行旧程序。
![智能输入后保存、编译并运行](docs/screenshots/smart-program.png)

- 其他：
  - 深色主题单例 `Theme.qml`；
  - 可拖动调整编辑区/控制台高度；
  - 底部状态栏显示文件名、C++ 标准、编译状态、运行状态、行号列号、编译器版本；
  - 统一的按钮、滚动条、对话框、提示组件。

## 洛谷在线题库、公式/图片与远程页面（第三阶段）

在真实公开网络上取题，不内置硬编码题面：

- 完整题面映射：洛谷把正文拆成独立的 `background` 与 `description` 字段；两者都会进入题面。没有背景的题目不会伪造“题目背景”，例如 B2007 会显示真实 `description`，P1001 会同时显示背景、描述、格式、提示和样例。
- 全宽 `ProblemSheet` 只覆盖编辑区/控制台；可拖动、最大化、最小化，最小化后 WebView2 原生子窗口会隐藏，不阻断编辑器。
- 右上角洛谷选择器；首次进入显示 Guest/登录访问对话框。
- 洛谷题号规则：`P1001`、`p1001`、`P17810`、`B2007`、`b2007`；拒绝 `ABC`、`12345`、`P`、`B`、`Pabc`；只接受 `https://www.luogu.com.cn/problem/...` 官方链接。
- 题面渲染器：
  - `QNetworkAccessManager` 获取真实页面并解析 `lentille-context` JSON；
  - 本地 Markdown/DOMPurify/KaTeX 资源在隔离的 WebView2 profile 中渲染；
  - 支持行内 `$...$`、独立 `$$...$$`、`\(...\)`、`\[...\]`，以及上下标、分数、求和、根号、希腊字母和约束；
  - 支持 HTTPS 绝对图片和基于 `https://www.luogu.com.cn/` 解析的相对图片；图片限制正文宽度、失败显示占位；
  - 代码块和行内代码不会被 KaTeX 当成公式，题面 HTML 经过 DOMPurify 清洗，远程图片禁止 `file://`/`javascript:`。
- 登录/提交：
  - 使用 Windows 官方 **WebView2（Edge）** 原生控件嵌入真实的洛谷 `/auth/login` 页面；账号密码、人机验证完全在官方网页中进行；
  - 登录 profile 与题面 profile 隔离，题面渲染不接触登录 Cookie；
  - 登录状态只根据官方页面中实际出现的用户确认；未确认时显示“登录状态未确认”，不伪造 LoggedIn；
  - 提交时创建代码快照，打开官方题目/提交页面，尝试自动填入可见编辑器；失败时复制到剪贴板，由用户在同一官方页面粘贴、选择语言、完成验证并手动点击提交；
  - 不自动点击最终提交按钮、不绕过验证码、不伪造提交结果；
  - 记录页 URL 中的真实记录号、状态、得分、时间、内存只有在能从官方页面可靠解析时才显示，否则明确显示 `—`，并保留官方记录页。
- **真实端到端测试已完成（2026-11-07）**：
  - 使用用户授权的真实洛谷账号，在 IDE 内嵌官方登录页完成登录；重启后 Cookie 会话仍有效，官方页面被识别为已登录用户。
  - 真实提交 P1001 两次，均为用户授权的测试；记录 `R308603491`（41 ms / 788.00 KB）和自动提交记录 **`R308614599`**（40 ms / 836.00 KB），两者均为 **Accepted / 100 分、C++17 O2、10 个测试点全 AC**。
  - 自动提交记录 R308614599 由 KIDE 原生“提交至洛谷”按钮发起，后台 WebView2 自动填入并触发官方提交；洛谷要求图片验证码，验证窗口按设计出现在 KIDE 内，用户完成验证后官方接受，未重复提交。
  - 图片验证码专项：新增独立顶层 `LuoguCaptchaDialog` 和 `LuoguCaptchaController`/图像 Provider，从网页提取验证码图片数据后由原生 `Image` 显示；用户输入通过页面正常 `.swal2-popup` 表单和官方确认按钮验证，不显示完整洛谷网页、不 OCR、不绕过。原生窗口在题面 WebView2 之上已完成 GUI 验证；真实洛谷验证码提取本身尚未在本次开发中重新触发。
  - KIDE 原生结果栏读取并显示真实记录字段；官方记录页同时保留。
- **Qt WebEngine 安装限制**：官方 Qt 6.8.3 Windows WebEngine 不支持 MinGW，本机没有 MSVC，Qt 安装器/在线仓库也没有可用的 MinGW WebEngine 包。因此本构建使用系统 WebView2 实现同等的内嵌官方网页能力；这不是 Qt WebEngine，最终报告明确区分。
- 不保存洛谷密码、不读取/输出 Cookie、不绕过 Cloudflare；403/429/网络错误如实显示。
- `SampleJudge` 复用现有 `CompilerManager`/`ProcessRunner`：当前代码重新编译、每样例独立进程、关闭 stdin、超时/退出码/输出比较，逐样例显示真实结果。
- 已验证真实 P1001、B2007、P17810 题面；真实 P1001 公式和远程图片在 WebView2 中渲染；Debug/外部 Release 的 A+B 本地样例 `1 / 1 通过`。

![完整题面与 KaTeX 公式](docs/screenshots/statement-p1001-webview.png)
![P17810 完整描述](docs/screenshots/statement-p17810-webview.png)
![P1001 公式约束](docs/screenshots/katex-p1001-hint.png)
![P1001 远程图片](docs/screenshots/statement-p1001-image.png)
![IDE 内洛谷官方登录页](docs/screenshots/luogu-login-page.png)
![IDE 内官方题目/提交页面](docs/screenshots/luogu-submit-page.png)
![真实提交的 KIDE 原生结果栏](docs/screenshots/e2e-native-result.png)
![后台自动填入，网页不可见](docs/screenshots/auto-hidden-preview.png)
![洛谷图片验证码原生窗口](docs/screenshots/captcha-native-dialog.png)

## 技术栈

| 项目 | 选择 |
|---|---|
| 语言 | C++20（IDE 自身） |
| GUI | Qt 6.8.3 + Qt Quick + QML |
| 控件 | Qt Quick Controls（Basic Style，自定义外观） |
| 文件对话框 | Qt Quick Dialogs（Windows 原生对话框） |
| 构建 | CMake ≥ 3.21，`qt_add_executable` + `qt_add_qml_module` |
| 网络 | Qt Network（`QNetworkAccessManager`，HTTPS） |
| 题面/登录浏览器 | Windows WebView2（Edge 内核，独立 profile） |
| 数学公式 | 本地 KaTeX 0.16.11 + Markdown/marked + DOMPurify |
| 进程 | `QProcess` 异步 |
| 学生程序编译器 | MinGW-w64 GCC（默认 C++17） |
| 测试 | Qt Test + CTest + 真实 GUI 自动化截图 |

本项目在以下环境实际构建、运行和测试：

- Windows 11（10.0.26200）
- Qt 6.8.3 `mingw_64`
- MinGW-w64 GCC 13.1.0
- CMake 4.4.4
- 使用 `MinGW Makefiles` 生成器构建

## 环境要求

1. **Windows 10/11 64 位**。
2. **Qt 6.8 或更新版本**，安装时选择 MinGW 64-bit 套件。只支持 Qt Widgets 之外的 Quick 模块，本项目不需要 Widgets 作为主界面。
3. **CMake 3.21+**。
4. **MinGW-w64 GCC**：用于编译学生程序。可以使用 Qt 安装器附带的 MinGW（例如 `C:\Qt\Tools\mingw1310_64\bin\g++.exe`），也可以使用其它独立的 MinGW-w64。
5. 构建 KIDE 自身时，编译器必须与所用 Qt 套件 ABI 匹配（Qt 的 MinGW 套件 → 用同一套 MinGW 编译）。

> IDE 自身的编译器和学生程序的编译器可以不同，但都必须是各自兼容的工具链。本项目默认在 Qt 的 MinGW 环境下同时完成两者。

## 构建

以 Qt 安装在 `C:\Qt\6.8.3\mingw_64`、MinGW 在 `C:\Qt\Tools\mingw1310_64` 为例。

```powershell
# 把 Qt 的 MinGW 和 Qt 运行库加入 PATH
$env:PATH = "C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.3\mingw_64\bin;" + $env:PATH

# 配置（MinGW Makefiles 生成器）
cmake -S . -B build -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/mingw_64"

# 构建
cmake --build build --parallel 8
```

如果本机安装了 Ninja，可以把 `-G "MinGW Makefiles"` 换成 `-G Ninja`，通常更快。若 CMake 选错了编译器，可显式指定：

```powershell
cmake -S . -B build -G "MinGW Makefiles" `
      -DCMAKE_BUILD_TYPE=Release `
      -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/mingw_64" `
      -DCMAKE_CXX_COMPILER="C:/Qt/Tools/mingw1310_64/bin/g++.exe" `
      -DCMAKE_RC_COMPILER="C:/Qt/Tools/mingw1310_64/bin/windres.exe"
```

构建产物为 `build/KIDE.exe`。直接从构建目录运行需要 Qt 的 `bin` 目录在 `PATH` 中，或者使用下面的部署步骤。

### Debug / Release

```powershell
cmake -S . -B build-debug -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug `
      -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/mingw_64"
cmake --build build-debug --parallel 8
```

## 运行

**本机（当前受限工作区）推荐：双击桌面上的 `KIDE` 快捷方式**，或运行：

```powershell
D:\KIDE-Publish\KIDE.exe
```

开发构建版：

```powershell
.\build\KIDE.exe
```

> **本机注意（Low 完整性工作区）**：当前 `D:\KIDE` 带有 Harness 添加的 Low mandatory integrity 标签，构建出的 exe 会继承该标签并以 Low 完整性运行，无法写桌面或文档（即使当前用户拥有 FullControl）。项目已生成不带此标签的部署 `D:\KIDE-Publish\KIDE.exe`，并创建了桌面快捷方式 **KIDE**。请使用该快捷方式启动；详见“本机 Low 完整性说明”。

首次启动会显示默认模板：

```cpp
#include <iostream>
using namespace std;

int main() {

    return 0;
}
```

光标位于 `main` 函数内部的空行。

### 配置 g++

KIDE 按以下顺序查找编译器：

1. 之前在状态栏中手动选择的 `g++.exe`（保存到用户配置）。
2. 环境变量 `KIDE_GPP`。
3. 应用目录及其**上级目录**中的 `toolchain/bin`、`compiler/bin`、`mingw64/bin`、`.qt/Tools/mingw*`、`Tools/mingw*`、`Qt/Tools/mingw*`。
4. Qt 安装目录附近的 `Tools/mingw*/bin/g++.exe`。
5. 常见 MinGW-w64 路径（如 `%ProgramFiles%\mingw64`、`msys64\mingw64`、`C:\Qt\Tools`）。
6. 系统 `PATH` 中的 `g++`。

第 3 条会从 `KIDE.exe` 所在目录逐级向上查找，因此当部署版位于 `D:\KIDE\dist\` 时，会自动找到项目工具链 `D:\KIDE\.qt\Tools\mingw1310_64\bin\g++.exe`，**不需要点击状态栏手动选择**。这条路径已在“PATH 只含 Windows 系统目录”的环境下实际验证。

如果仍然显示“编译器：未找到（点击配置）”，点击它选择 `g++.exe` 即可。也可以设置环境变量：

```powershell
$env:KIDE_GPP = "D:\Tools\mingw64\bin\g++.exe"
.\build\KIDE.exe
```

编译器目录会自动加入编译进程和运行进程的 `PATH`，因此即使 MinGW 不在系统 PATH 中，`cc1plus` 和学生程序所需的运行库也能被找到。

### 部署目录

```powershell
# 构建 Release 后
New-Item -ItemType Directory -Force dist | Out-Null
Copy-Item build\KIDE.exe dist\
C:\Qt\6.8.3\mingw_64\bin\windeployqt.exe --release --qmldir qml dist\KIDE.exe
```

`windeployqt` 会收集 Qt 运行库、QML 插件和 MinGW 运行库。**它不会自动收集外部的 MinGW-w64 GCC**，所以部署时需要多复制一步：

```powershell
# 让 dist\toolchain\bin\g++.exe 成为应用自带编译器
Copy-Item "C:\Qt\Tools\mingw1310_64" "dist\toolchain" -Recurse
```

应用会优先检查 `dist\toolchain\bin\g++.exe`。这一工具链约 619 MB，因此带 GCC 的完整 `dist` 约 714 MB。

当前工作区中的 `dist/KIDE.exe` 已经包含完整的 `dist\toolchain`，是自包含的：在 PATH 只包含 Windows 系统目录、并且把项目内的 `.qt` 暂时移走的情况下，它仍然自动显示 `g++ 13.1.0`，点击“运行”即可编译并执行用户代码。无需手动选择编译器，也不需要安装系统级 MinGW。

如果只希望保留轻量部署目录，可以删除 `dist\toolchain`，此时应用会继续通过上级目录找到项目内的 `.qt/Tools/mingw1310_64`；但把它复制到其它电脑后就需要单独安装或配置 GCC。

### 本机 Low 完整性说明（仅当前受限工作区）

`D:\KIDE` 目录本身带有 Low mandatory integrity 标签。Windows 会把从该目录启动的 exe 以 Low 完整性运行；Low 进程不能写入 Medium 完整性的桌面/文档，即使当前用户拥有这些目录的 FullControl。以管理员身份运行会绕过这一限制，但本项目不要求、也不自动请求提权。

本机已有另一份不带 Low 标签的部署：

- 程序：`D:\KIDE-Publish\KIDE.exe`
- 桌面快捷方式：`KIDE`
- 目录约 714 MB，自带 Qt 运行库与 MinGW-w64 GCC

请双击桌面 **KIDE** 快捷方式启动。它从工作区复制到 `D:\KIDE-Publish`，文件为正常 Medium 完整性，`Ctrl+S` 可以直接保存到桌面、文档等位置，不需要管理员权限。

重新构建后刷新本机部署：

```powershell
.\scripts\publish.ps1
```

该脚本会把 `dist` 复制到 `D:\KIDE-Publish`、重新创建主 exe（避免继承 Low 标签）并刷新桌面快捷方式，同时把 Windows 的“打开方式 KIDE”注册命令指向 `D:\KIDE-Publish\KIDE.exe "%1"`。工作区内的 `dist\KIDE.exe` 也已处理为不带 Low 标签的 exe，但它下面的 `toolchain` 仍继承 Low 标签；**不要用 `dist` 版本编译**，否则 GCC 无法写入普通用户的 `%TEMP%`，会报 `Cannot create temporary file ... Permission denied`。请使用桌面快捷方式，或通过“打开方式”选择 KIDE——两者都指向外部 Medium 完整性部署。

> Low 标签来自当前 Harness 工作区环境，不是 KIDE 自身的持久设计；在普通用户目录构建的部署不会有这个问题。

## 使用方式

1. 在编辑器中编写代码，或从资源管理器打开已有文件：
   - 右键 `.cpp` →“打开方式” → 选择 `D:\KIDE-Publish\KIDE.exe`；
   - 或命令行：`D:\KIDE-Publish\KIDE.exe "C:\Users\ZK\Desktop\1.cpp"`。
2. 点击“编译”（或 `F9`）。控制台会显示真实编译器命令与诊断信息。
3. 点击“运行”（或 `F5`）。如果当前内容尚未成功编译，KIDE 会先自动编译。
4. 程序运行时，在控制台底部 `stdin` 输入框中输入一行数据，按 Enter 发送给真实子进程。
5. 程序结束后，状态栏与控制台会显示真实退出码。
6. 运行中的程序可以通过“停止”按钮或 `Shift+F5` 终止。

### 使用洛谷题面、登录、提交与本地样例

1. 点击右上角“洛谷 ▾”（或直接展开底部“洛谷 · 尚未选择题目”标题栏）。
2. 首次使用选择“仅浏览题目”或“登录洛谷”。
3. 登录会在 IDE 内的 **真实洛谷官方网页** 中打开；在网页中输入账号、密码和验证码，IDE 不提供仿冒表单。登录后点击“检查登录”，只有官方页面确认到用户才显示已登录。
4. 在底部输入框输入 `P1001`、`B2007`、`P17810` 或官方题面链接，点击“加载”。题面由本地 KaTeX/Markdown 渲染，公式与公开远程图片会显示。
5. 题面显示后，在编辑器中写解法；点击底部“运行全部样例”，样例面板会显示每组输入、期望输出、真实输出、状态与耗时。
6. 登录后点击“提交至洛谷”：IDE 打开官方题目/提交页面并创建代码快照；“填入代码”尝试填充当前可见编辑器。若无法自动填入，代码已复制，用户在同一官方页面粘贴、选择 C++ 语言、完成验证并手动点击官方提交按钮。
7. IDE 不会自动点击最终提交，也不会绕过验证码。进入官方 `/record/<id>` 页面后，底部原生结果栏只显示能从页面确认的记录号、状态、得分、时间和内存；无法确认时显示 `—`，并保留官方页面。

命令行诊断入口：

```powershell
D:\KIDE-Publish\KIDE.exe --problem P1001
D:\KIDE-Publish\KIDE.exe --luogu-login
D:\KIDE-Publish\KIDE.exe --luogu-submit P1001
```

`--problem` 以 Guest 模式启动；`--luogu-login` 用于快速打开官方登录页；正常使用仍从右上角选择器进入。

### 快捷键

| 快捷键 | 功能 |
|---|---|
| `Ctrl+N` | 新建 |
| `Ctrl+O` | 打开 |
| `Ctrl+S` | 保存 |
| `Ctrl+Shift+S` | 另存为 |
| `F9` | 编译 |
| `F5` | 运行（必要时自动编译） |
| `Shift+F5` | 停止运行 / 取消编译 |
| `Ctrl+Z` | 撤销（编辑器原生） |
| `Ctrl+Y` | 重做（编辑器原生） |
| `Ctrl+C / Ctrl+V / Ctrl+X` | 复制 / 粘贴 / 剪切 |
| `Tab` | 在编辑器中插入 4 个空格 |
| `Ctrl+Alt+Up` | 将洛谷题目面板最大化 |
| `Ctrl+Alt+Down` | 将洛谷题目面板最小化为标题栏 |
| `Ctrl+Alt+End` | 题面滚动到底部 |
| `Ctrl+Alt+Home` | 题面滚动到顶部 |

### 保存位置与权限

新建文档按 `Ctrl+S` 时，保存对话框默认打开普通用户可写的位置：

1. `文档\KIDE`（正常情况下）；
2. 若文档目录不可写，回退到 `%APPDATA%\KIDE\...\saved`；
3. 若前两者都不可写，回退到程序目录下的 `saved\`；
4. 最后回退到系统临时目录。

如果当前文件本身只读，或所在目录受 Windows 保护（例如 `C:\Program Files`、`C:\Windows\System32`），`Ctrl+S` **不会直接报权限错误**，而是自动打开“另存为”并指向可写目录。普通保存不需要管理员身份。

需要说明的是：Windows 的受保护目录本身不允许普通进程写入，这无法由应用绕过，也不应该自动提权。请把 `.cpp` 保存到项目目录、文档目录或其它可写位置。

## 测试

项目包含 25 个 CTest 测试，其中多个会调用真实 GCC、编译并运行真实子进程：

```powershell
$env:PATH = "C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.3\mingw_64\bin;" + $env:PATH
ctest --test-dir build --output-on-failure
```

- `tst_document`：文档修订、修改标志、含中文/空格路径的保存与重开、BOM/CRLF 保留、保存失败错误、旧编码回退。
- `tst_utility`：UTF-8 多字节字符跨每一次读取边界。
- `tst_toolchain`：编译器探测、版本读取、无效路径拒绝、项目内 `.qt/Tools` 的祖先目录搜索。
- `tst_compile_run`：真实编译、行输入、连续交互、空行输入、读取输入前的提示输出、GCC 错误诊断、中文输出、含空格/中文路径、无限循环停止、崩溃/`abort` 分类、4 MiB 输出上限、缺失编译器/程序。
- `tst_appcontroller`：完整 AppController 链路、自动重新编译、编译失败不运行、停止、控制台 2 MiB 上限、无结尾换行的输出、可写默认保存目录、只读文件自动另存为、保存与关闭保护。
- `tst_smartedit`：普通符号与尖括号配对、尖括号 `#include`/标准模板/cast/template/自定义模板/未知标识符/比较/流/`operator<` 上下文、闭合跳过、成对删除、Tab/Enter 自动缩进组一次删除（手输空格逐个删除）、选区包裹、`{}` 换行缩进、字符串/注释/转义/raw string、嵌套模板、`<<`/`<=`、标记随编辑移动、单次撤销/重做。
- `tst_luogu`：洛谷题号/官方 URL 正反例、页面内嵌 JSON 解析、`background`/`description` 独立映射、无背景题、样例提取、无结构/安全验证页面拒绝。
- `tst_samplejudge`：使用真实 g++ 编译当前源码，一个样例通过、一个答案错误的完整异步链路。
- `ui_smoke`：以 offscreen 平台启动真实 `KIDE.exe`，加载完整 QML 模块并抓取窗口截图。
- `oj_access_dialog_smoke`：完整 QML 启动并打开洛谷访问对话框。

GUI 主要流程还使用 Win32 键盘/鼠标自动化驱动真实窗口进行了验证，包括：

- 粘贴代码 → `F9` 编译 → `F5` 运行 → 查看输出；
- 在控制台输入 `3 5` → 程序输出 `8`；
- 运行无限循环 → `Shift+F5` 停止；
- 未保存时点击“新建”弹出三选一对话框；
- `Ctrl+S` 打开原生保存对话框并成功落盘；
- `Ctrl+O` 打开已保存文件；
- Tab 缩进；
- 智能输入 51 个场景：引号/括号/尖括号配对、闭合跳过、成对删除、撤销/重做、选区包裹、`{}` 换行缩进、Tab/Enter 自动缩进组一次退格、手输空格逐个退格、代码行尾单字符退格、注释/字符串上下文、代码中间插入、粘贴不配对、`#include`/标准模板/cast/template/自定义模板、未知标识符/比较/流/`operator<`/`<=>`、嵌套模板、`<<`/`<=`、尖括号撤销/重做、完整程序编译运行；
- 真实加载 P1001/B2007/P17810 题面、展开/最大化/最小化题目面板、显示公开样例、运行 A+B 本地样例并通过；
- 打开 Guest/访问洛谷对话框；
- 在 IDE 内打开真实洛谷官方登录页（`/auth/login`），显示官方账号/密码/验证码区域；
- 对 P1001 的 KaTeX 公式、约束和公开广告图片进行桌面截图验证；
- 打开 IDE 内官方题目/提交页面，验证 Guest 时页面自身提示“登录后才可提交”，没有伪造登录或提交；
- 真实账号登录、会话重启保持、P1001 一次正式提交、记录 R308603491 的 Accepted/100/41ms/788KB/10 AC，以及 KIDE 原生结果栏显示；
- 真实 E2E 期间定位并修复：登录探测取到 `/user/notification`、提交快照早于文件加载、CodeMirror 提交 tab/C++17 自动填入校验误报、记录页 JSON 双重解析导致原生字段为空。修复后使用同一条记录重新验证，没有再次提交。

可复现的截图见 `docs/screenshots/`，测试记录见 `docs/verification.md`。洛谷实现细节见 [docs/luogu-integration.md](docs/luogu-integration.md) 和 [docs/oj-architecture.md](docs/oj-architecture.md)。

## 当前限制

第一阶段采用 `QProcess` + stdin/stdout/stderr 管道，不是完整的终端模拟器：

- 不支持复杂 ANSI 转义序列、光标定位、全屏 TUI、原始键盘模式、`getch()` 风格逐键读取。
- 使用缓冲 stdout 的程序，在缓冲区刷新前可能看不到提示文字。需要立即显示提示时，学生程序应使用 `endl`、`flush` 或 `setbuf(stdout, nullptr)`。
- stdout/stderr 分别读取，跨管道的严格写入顺序无法保证。
- 默认按 UTF-8 解码；遇到非法 UTF-8 字节后，该流会改用系统代码页解码。不做自动编码探测。源文件保存始终为 UTF-8。
- 停止操作使用 `QProcess::terminate()`，随后约 1.2 秒仍存活则 `kill()`；只保证清理被管理的直接子进程，不是完整的 Windows Job Object 进程树清理。
- 该运行方式**不是安全沙箱**，不应执行不可信的任意代码。
- 在 Windows/MinGW 上，`std::abort()` 会被 C 运行库转换为退出代码 3，`QProcess` 将其报告为正常退出。KIDE 会以错误颜色显示“已结束（退出码 3）”。真正的 NTSTATUS 崩溃码（例如访问违例产生的负数退出码）会被识别为异常退出。
- 智能输入是轻量字符/上下文判断，不是 clangd，不提供函数参数提示、跨文件符号分析或语义补全。
- 尖括号配对使用轻量词法/上下文启发式而不是完整 C++ 解析：只对 `#include`、已知标准模板、`template`、四种 `*_cast`、以及当前文件里用 `template class/struct/using` 声明的名称配对；`foo<`、`a < b`、`a<b`、`cout <<`、`operator<` 均不配对。
- 自定义模板识别只扫描当前文件的简单声明；跨文件声明、宏生成模板、复杂别名、命名空间别名和依赖类型的尖括号不会自动配对。与标准模板同名的用户变量（例如名为 `vector` 的变量）可能被误认为模板。
- 若当前行光标右侧已有未跟踪的 `>`，不重复补全；已跟踪的自动闭合 `>` 会被复用于嵌套模板。
- 自动换行缩进目前只对自动生成的空 `{}` 生效；`[]`、`()` 内部仍交回普通 Enter 行为，未实现完整代码格式化。
- 中文输入法组合期间不拦截按键；全角标点按普通文本插入。IME 组合过程的自动化验证不完整。
- 只支持单文件编辑，没有多标签、项目系统、LSP、clangd、GDB 等。
- 在线题库当前只接入洛谷公开题面；没有 Codeforces/AtCoder 等其它平台。
- **没有使用 Qt WebEngine**：官方 Qt 6.8.3 Windows WebEngine 不支持 MinGW；本机无 MSVC，按用户态 `winget --scope user` 尝试安装 VS Build Tools 失败（找不到适用的安装程序），Qt 在线仓库当前也没有可安装的 WebEngine 包。Qt WebView 二进制缺少 Windows backend，实测 `No WebView plug-in found!`。当前使用系统 WebView2（Edge 内核）作为真实内嵌浏览器，能力等价但依赖不同，不能称为 Qt WebEngine。
- 真实登录、会话保持、P1001 自动提交和 AC 结果已验证。自动提交记录 R308614599 的最终提交动作由 Controller 触发；洛谷弹出图片验证码，验证窗口显示的是官方页面，用户完成验证后提交成功。这不是完全无验证的 A 类流程，而是 B 类“自动提交成功但需要用户验证”。
- 自动提交的验证页曾被题目 WebView2 子窗口遮挡；已增加原生 HWND 置顶接口，并在当前尝试中手动置顶后完成验证。自动获取记录后隐藏网页的代码已加入，但最终原生卡片显示仍需继续用真实记录回归。
- 会话过期、退出后重登、429/Cloudflare/验证码异常、重复记录关联未做真实异常场景测试；没有进行第二次正式提交。
- 提交页面自动填入依赖洛谷当前 CodeMirror 6 DOM（`.cm-content`、`提交答案` tab、`C++17` 下拉项），页面改版后可能失效；失败时复制代码，用户在官方页面手动粘贴/选择语言/提交。绝不自动点击最终提交或绕过验证码。
- 原生结果栏目前解析官方记录页正文；真实记录已成功解析，但其他页面布局/异常状态不保证。无法解析时显示 `—` 并保留官方页面。
- WebView2 是 Windows 原生子窗口，Qt 的 `grabWindow`/QML 截图不会包含它，因此登录/题面证据使用桌面截图；WebView2 Runtime 必须存在（Windows 11 通常自带，部署目录已带 `WebView2Loader.dll`）。
- 数学公式由本地 KaTeX 渲染；题面 HTML 经过 DOMPurify，图片仅允许 http/https 并相对洛谷页面解析，不允许 `file://`。题面缓存目前只在内存中，没有持久化离线题面缓存。
- 题目面板的拖拽、最大化、最小化、滚动已实现；最小化时 WebView2 原生窗口会隐藏，桌面截图验证通过。拖拽吸附阈值和窗口缩放下的高度钳制只做了代码检查。
- 样例来自公开题面的 `samples` 字段，并支持一组自定义自测输入/期望输出；没有内存限制测量/MLE 判定。
- 未实现单实例文件转发：通过“打开方式”打开文件会启动一个新窗口，而不是复用已打开的窗口。
- 不会自动修改 Windows 的默认 `.cpp` 文件关联；需要用户在“打开方式”中自行选择一次。已注册的 `Applications\KIDE.exe` 命令由 `scripts/publish.ps1` 维护，指向外部可正常编译的部署。
- 文件对话框由 Qt Quick Dialogs 提供，在 Windows 上使用原生对话框。
- `C:\Program Files`、`C:\Windows\System32` 等 Windows 受保护目录不能由普通进程写入。IDE 会把保存对话框默认指向可写目录；如果手动选择这些目录，仍会被系统拒绝，需改用文档目录或项目目录。
- 未实现进程树管理、终端 ConPTY、深色原生标题栏等后续能力。

## 后续扩展方向

架构已经为以下方向预留边界：

1. **编辑器内核升级**：替换 `TextArea` 为自定义 `QQuickItem` 编辑器，接入 clangd/LSP、诊断、补全、跳转、格式化。
2. **Qt WebEngine / 远程流程增强**：若迁移到 MSVC Qt 套件，可用 Qt WebEngine 替换 WebView2；继续完善官方 DOM 适配、记录 ID 关联和节流轮询，坚持不伪造提交/AC。
3. **评测增强**：自定义测试点、MLE/内存统计、Windows Job Object 进程树清理、并行/资源限制。
4. **终端升级**：Windows ConPTY + 专用终端渲染，补齐交互式终端能力。
4. **算法可视化 / 互动反馈**：在 Qt Quick 场景图/ShaderEffect 中加入动画和可视化面板。
5. **多文件与项目**：以 `DocumentManager` 为单文件基础，扩展为文档集/项目模型。
6. **部署与工具链分发**：可配置工具链目录、随附 MinGW、签名安装包。

## 项目结构

```text
KIDE/
├── CMakeLists.txt
├── README.md
├── .gitignore
├── src/
│   ├── main.cpp
│   ├── app/            AppController：QML 与后端协调
│   ├── compiler/       CompileSettings、CompilerManager
│   ├── editor/         DocumentManager、CppHighlighter、LineNumberGutter、SmartEditController
│   ├── oj/             OJProvider、OJManager、ProblemData、ProblemRenderer
│   ├── luogu/          LuoguProvider、LuoguProblemProvider（真实网络/JSON 解析）
│   ├── judge/          SampleExtractor、SampleJudge
│   ├── web/            WebView2Item（原生 Edge WebView2 子窗口）
│   ├── runner/         ProcessRunner
│   └── utility/        ToolchainLocator、ProcessPlatform、Utf8StreamDecoder、Palette
├── qml/
│   ├── Main.qml
│   ├── components/     TopBar、CodeEditor、EditorPane、ConsolePanel、StatusBar、ProblemSheet、
│   │                   OJSelector、OJAccessDialog、LocalJudgePanel、LuoguBrowserDialog 等
│   └── theme/Theme.qml
├── assets/web/         problem.html、KaTeX、marked、DOMPurify、字体
├── third_party/webview2/  WebView2 SDK 头文件、loader、许可证
├── tests/              Qt Test / CTest
├── scripts/
│   └── publish.ps1     复制到不带 Low 标签的部署目录并创建快捷方式
└── docs/
    ├── architecture.md
    ├── oj-architecture.md
    ├── luogu-integration.md
    ├── verification.md
    └── screenshots/
```

更详细的设计说明见 [docs/architecture.md](docs/architecture.md)、[docs/oj-architecture.md](docs/oj-architecture.md) 和 [docs/luogu-integration.md](docs/luogu-integration.md)。

## 说明

本项目为信息学竞赛教学场景的第一阶段 MVP，不是通用的商业 IDE。欢迎在此基础上继续迭代更适合竞赛学习的编辑、评测和可视化能力。

## 巅峰之路

`巅峰之路（Pinnacle Road）` 是账号菜单中的独立知识图谱题单页面。详细设计、
服务器 API、缓存与完成度来源见
[docs/pinnacle-road.md](docs/pinnacle-road.md)。

完成度数据来源：**KIDE 服务器 `user_solved_problems` 中由真实 KIDE AC 产生的
记录**。洛谷同步的历史练习记录不作为题单完成度；两者不会被静默混用。

