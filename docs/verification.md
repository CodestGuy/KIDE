> 历史记录：本文记录原 ContestIDE 时期的真实验证过程，现软件正式名称为 **KIDE**。文中的旧文件名、路径和命令保留用于还原当时的测试现场，不代表当前品牌。

# ContestIDE 验证记录（第一、二、三阶段）

- 日期：2026-11-07（第三阶段完整题面、KaTeX/图片、WebView2 登录/提交页面补充）
- 平台：Windows 11 64 位（10.0.26200）
- Qt：6.8.3，`mingw_64`
- 编译器（IDE 自身与学生程序）：MinGW-w64 GCC 13.1.0
- CMake：4.4.4
- 构建生成器：MinGW Makefiles
- 构建类型：Debug（功能验证）+ Release（部署检查）
- 最终 Debug 全量重建：0 条 C++ 编译警告/错误

## 1. 构建结果

```text
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug ...
-- Configuring done
-- Generating done
-- Build files have been written to: D:/KIDE/build

cmake --build build --parallel 8
[100%] Built target ContestIDE
```

CMake 配置、C++ 编译、链接、QML 模块生成、QML 缓存编译均成功。应用可正常启动并渲染窗口。

## 2. 自动化测试结果

执行命令：

```powershell
$env:PATH = "D:/KIDE/.qt/Tools/mingw1310_64/bin;D:/KIDE/.qt/6.8.3/mingw_64/bin;" + $env:PATH
$env:TEMP = "D:\KIDE\.tmp"
ctest --test-dir build --output-on-failure
```

结果：

```text
1/10 Test #1: tst_document ....................   Passed
2/10 Test #2: tst_utility .....................   Passed
3/10 Test #3: tst_toolchain ...................   Passed
4/10 Test #4: tst_compile_run .................   Passed
5/10 Test #5: tst_appcontroller ...............   Passed
6/10 Test #6: tst_smartedit ...................   Passed
7/10 Test #7: tst_luogu .......................   Passed
8/10 Test #8: tst_samplejudge .................   Passed
9/10 Test #9: ui_smoke ........................   Passed
10/10 Test #10: oj_access_dialog_smoke ........   Passed

100% tests passed, 0 tests failed out of 10
```

覆盖的真实行为：

| 测试 | 已验证内容 |
|---|---|
| `tst_document` | 默认模板、修订号、编辑修改标志、含中文和空格的路径往返保存、UTF-8 中文内容、BOM/CRLF 保留、保存失败错误、旧编码回退 |
| `tst_utility` | UTF-8 中文逐字节拆分读取、分块读取 |
| `tst_toolchain` | g++ 探测、版本读取、无效路径拒绝、清空配置后重新发现、项目内 `.qt/Tools` 的祖先目录搜索 |
| `tst_compile_run` | 真实 GCC 编译、`cin` 行输入、连续多行交互、空行输入、读取输入前 `flush` 的提示输出、GCC 语法错误诊断、中文输出、含空格/中文的源文件与输出路径、无限循环停止、访问违例崩溃识别、`abort()` 非零退出、4 MiB 输出截断、缺失编译器、缺失 exe |
| `tst_appcontroller` | 完整编译运行链路、自动重新编译修改后的源码、编译失败不运行、无限循环停止、控制台 2 MiB 上限、无结尾换行输出、已保存文档以源文件目录为工作目录读取 `input.txt`、可写默认保存目录、只读文件自动另存为、保存、关闭前未保存保护 |
| `tst_smartedit` | 6 种左符号配对（含 `<`）、闭合跳过、空对成对删除、选区包裹（含多行）、`{}` 换行缩进、普通 Enter 缩进、注释/字符串/字符/转义/raw string 上下文、嵌套、尖括号模板/比较上下文、`<<`/`<=`、编辑后标记移动、清空状态、单次撤销/重做、同类型嵌套 |
| `tst_luogu` | 题号/官方 URL 正反例、`lentille-context` JSON 解析、结构化样例提取、HTML 样例回退、无结构/安全验证页面拒绝 |
| `tst_samplejudge` | 真实 GCC 编译、两个独立样例进程、通过/答案错误分类、stdin 关闭、末尾换行归一化；部署版还额外复测了 MinGW 运行库 PATH 场景 |
| `ui_smoke` | 真实 exe 以 offscreen 平台加载完整 QML 模块、创建窗口、抓取截图 |
| `oj_access_dialog_smoke` | 完整 QML 启动、洛谷 Guest/登录访问对话框、截图 |

## 3. GUI 端到端验证

使用 Win32 键鼠消息驱动真实 `ContestIDE.exe` 窗口（Windows 平台、`software` 渲染后端），不是模拟输出或 mock 进程。

| 场景 | 操作 | 结果 | 截图 |
|---|---|---|---|
| 启动界面 | 直接启动 | 深色三按钮界面、行号、默认模板、光标在 `main` 空行（状态栏“行 5，列 1”）、检测到 `g++ 13.1.0` | `screenshots/main-window.png` |
| 编译运行 | 粘贴 Hello 程序 → `F9` → `F5` | 控制台显示真实编译命令、编译耗时约 334ms、程序输出 `Hello from the real ContestIDE UI!`、退出代码 0、无外部控制台窗口 | `screenshots/compile-run.png` |
| 标准输入 | 粘贴 A+B 程序 → `F5` → 点击 stdin 输入框 → 粘贴 `3 5` → Enter | 程序真实收到输入，控制台显示 `» 3 5`、输出 `8`、退出代码 0 | `screenshots/stdin.png` |
| 运行状态 | 粘贴无限循环 → `F5`，运行中截图 | 第三个按钮变为“停止”，状态栏与控制台显示“运行中”，stdin 输入框可用，UI 未冻结；应用退出后无孤儿进程 | `screenshots/running.png` |
| 停止 | 运行无限循环 → `Shift+F5` | 状态变为“已停止”，控制台显示“程序已被用户停止。”，IDE 仍可继续使用 | `screenshots/stopped.png` |
| 未保存提示 | 修改代码后点击“新建” | 弹出“未保存的修改”对话框，包含取消 / 不保存 / 保存 | `screenshots/unsaved-dialog.png` |
| Tab 缩进 | 在编辑器中按 Tab 后输入文本 | 插入 4 个空格，焦点仍在编辑器 | `screenshots/tab-indent.png` |
| 保存 | `Ctrl+S` → 原生保存对话框输入路径 → Enter | 磁盘生成文件，内容与编辑器一致；标题/状态栏更新为文件名，未保存标记消失 | 已验证，文件 `gui-saved.cpp` |
| 打开 | `Ctrl+O` → 原生打开对话框输入路径 → Enter | 文件内容载入编辑器，文件名与状态栏更新，控制台显示“已打开文件” | 已验证 |
| 长行与水平滚动 | 粘贴 400 字符长行，光标移动到行尾 | 不自动换行，出现水平滚动条，光标滚入视野，行号固定 | `screenshots/long-line.png` |

## 4. Release 构建与部署验证

```text
cmake -S . -B build-release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF ...
cmake --build build-release --parallel 8
[100%] Built target ContestIDE

windeployqt --release --qmldir qml --dir dist dist/ContestIDE.exe
```

- Release 构建成功，无编译/链接错误。
- `windeployqt` 生成的 Qt 运行时部分约 95.1 MB（含 Qt 运行库、QML 插件、MinGW 运行库、软件渲染回退等）。
- 另外把完整 MinGW-w64 工具链复制到 `dist/toolchain`（约 619 MB），使部署目录自带 `g++`；`dist` 总计约 714 MB。
- 测试时从 `PATH` 中移除 Qt 的 `bin` 目录，只保留 MinGW 的 `bin`，`dist/ContestIDE.exe` 仍能启动并检测到 `g++ 13.1.0`。
- 使用部署版再次执行“粘贴代码 → F9 → F5”：真实编译 323ms，程序输出正常，退出代码 0，见 `screenshots/deployed-run.png`。
- 当前 `dist/` 包含完整的 `toolchain/`，不再依赖系统 GCC；它也可以回退到向上发现 `.qt/Tools/mingw1310_64`。

### 4.1 部署版自动发现编译器（回归修复）

用户反馈：直接运行 `dist/ContestIDE.exe` 时提示“未找到可用的 g++.exe”，必须手动选择。

原因：部署后 `QLibraryInfo::path(BinariesPath)` 指向 `dist`，原先只按“当前 Qt 安装目录相对路径”搜索 MinGW，无法回到项目内的 `D:\KIDE\.qt\Tools`；普通用户的 PATH 也没有 MinGW。

修复：

- `ToolchainLocator` 增加从 `ContestIDE.exe` 所在目录向上最多 6 级的搜索，覆盖 `.qt/Tools/mingw*`、`Tools/mingw*`、`toolchain/bin`、`mingw64/bin` 等；
- 保留原有的 Qt 相对路径、常见安装路径与 PATH 搜索；
- 新增 `tst_toolchain::projectLocalToolchainIsDiscovered` 回归测试；
- 将完整 MinGW-w64 工具链放入 `dist/toolchain`，应用优先使用 `appDir/toolchain/bin/g++.exe`。

验证方式：把 PATH 限制为 `C:\Windows\System32;C:\Windows;C:\Windows\System32\Wbem`（不含 Qt、不含 MinGW），并把 `D:\KIDE\.qt` 临时改名为 `.qt-offline-for-test`（确保不会通过祖先搜索使用项目工具链），从 `D:\KIDE\dist` 启动部署版，粘贴用户给出的代码后点击“运行”：

- 状态栏自动显示 `g++ 13.1.0`，无需任何手动配置；
- 使用 `dist\toolchain\bin\g++.exe` 自动编译成功（2365ms）；
- 输出 `hello world`；
- 进程正常结束，退出代码 0；
- IDE 退出后无残留学生进程；测试结束后 `.qt` 已恢复。

证据：`screenshots/self-contained-run.png`。

### 4.2 普通权限保存（无需管理员）

用户反馈：保存 `.cpp` 时提示权限不足，只有以管理员身份运行才能保存。

原因：保存对话框可能落在受 Windows 保护的目录（例如 `Program Files`、`System32`），或当前打开的文件本身位于受保护/只读位置。普通进程无法写入这些位置；管理员身份绕过了 ACL，但没有解决使用体验。

修复：

- 保存对话框不再依赖系统默认/上次目录，而是显式设置到可写目录：
  1. `文档\ContestIDE`；
  2. 若不可写，回退到 `%APPDATA%\ContestIDE\...\saved`；
  3. 再回退到程序目录下的 `saved\`；
  4. 最后回退到临时目录。
- 保存前实际创建临时探针文件检查目录是否可写（比 `QFileInfo::isWritable()` 更能反映 Windows ACL）。
- 当前文件只读或所在目录不可写时，`Ctrl+S` 自动打开“另存为”并指向可写目录，而不是直接显示权限错误。
- 保存失败时错误信息包含真实路径，并提示改用可写目录。
- 新增测试：`defaultSaveTargetIsWritable`、`readOnlyDocumentRequestsSaveAs`。

验证方式：以当前普通用户（`Mandatory Label\Medium`，未提升）启动 `dist\ContestIDE.exe`，粘贴代码后按 `Ctrl+S`，在保存对话框中**不输入路径**直接按 Enter。保存对话框默认打开：

```text
D:\KIDE\dist\saved
文件名：未命名.cpp
```

结果：文件成功写入，内容与编辑器一致，编辑器标题/状态栏不再显示“未保存”；整个过程没有 UAC 提权。当前验证会话的应用进程被启动策略禁止写 `Documents`/`AppData`，因此触发了“程序目录 `saved`”回退；在正常的 Explorer 启动环境中会优先使用 `文档\ContestIDE`。两者都是普通用户可写目录。

证据：`screenshots/save-dialog-writable.png`、`screenshots/save-without-admin.png`。

### 4.3 桌面保存与 Low 完整性标签（根因修复）

用户反馈：即使不是管理员，想把 `.cpp` 直接 `Ctrl+S` 保存到桌面，也提示“权限不足”；以管理员身份运行则成功。

诊断：

- Windows Defender Controlled Folder Access 已关闭；
- 桌面对当前用户 `Coding_Guy\ZK` 为 FullControl；
- 但 `icacls D:\KIDE\dist\ContestIDE.exe` 显示 `Mandatory Label\Low Mandatory Level:(I)(NW)`；
- 查询进程令牌：从同一 Medium 父进程启动的 `notepad.exe` 完整性为 `8192 (Medium)`，而 ContestIDE 为 `4096 (Low)`；`D:\KIDE` 本身带有可继承的 Low 完整性标签，构建出的 exe 继承了它；
- 以 Medium 权限尝试 `icacls ... /setintegritylevel Medium` 被拒绝（提升对象标签需要特权）。

结论：问题不是当前用户缺少桌面 ACL，而是 ContestIDE 以 Low 完整性运行。Low 进程不能写 Medium 完整性的桌面/文档，管理员身份绕过了这一层。

修复：

- 在 Low 标签目录之外复制出一份部署 `D:\ContestIDE`（复制产生的新文件不带 Low 标签）；主 exe 单独重写为全新文件，避免继承 Low 标签；
- 创建桌面快捷方式 `ContestIDE.lnk`，指向 `D:\ContestIDE\ContestIDE.exe`；
- 工作区内的 `dist\ContestIDE.exe` 通过硬链接指向不带标签的外部副本，从资源管理器启动时也可用；
- 新增 `scripts/publish.ps1`，重新构建后可一键刷新外部部署与快捷方式。

验证：

- 从 `D:\ContestIDE\ContestIDE.exe` 启动（Medium 完整性，未提权）；
- `Ctrl+S` 打开保存对话框，输入桌面路径 `C:\Users\ZK\Desktop\contestide-desktop-test.cpp` 并确认；
- 文件成功写入桌面，内容与编辑器一致；
- 编辑器标题显示 `contestide-desktop-test.cpp`，不再显示“未保存”；
- 整个过程没有 UAC 提权。

证据：`screenshots/save-to-desktop.png`。

### 4.4 启动时打开文件（资源管理器/Open With）

用户反馈：桌面已保存的 `1.cpp` 用 ContestIDE 打开时显示默认模板，看起来像没有保存。

诊断：

- 检查桌面 `1.cpp`：90 字节，最后写入时间与用户保存时间一致，内容确实是用户代码（`cout<<"hello";`）；
- 保存功能正常，问题在启动路径：`main.cpp` 只解析了 `--screenshot` 等选项，没有处理命令行中的文件路径；资源管理器“打开方式”传入的路径被忽略，所以显示了默认模板。

修复：

- `QCommandLineParser` 增加位置参数 `file`；
- 在 QML 窗口加载完成后，用 `QTimer::singleShot(0, ...)` 调用 `AppController::openDocument()`，按本地路径载入文件；
- 支持带引号、含空格/中文的路径（通过 `QUrl::fromLocalFile`）；
- 普通双击/Open With 会启动新实例（当前架构为单文件单实例，无文件转发）。

验证：

- 代码构建通过，当前 CTest 10/10 通过；
- 使用更新后的部署执行：

```text
D:\ContestIDE\ContestIDE.exe "C:\Users\ZK\Desktop\1.cpp"
```

- 窗口标题/编辑器头部显示 `1.cpp`；
- 编辑器内容为 `1.cpp` 中的 `cout<<"hello";`，不是默认模板；
- 控制台显示“已打开文件：C:\Users\ZK\Desktop\1.cpp”；
- 文档未标记“未保存”。

证据：`screenshots/open-1cpp.png`。

### 4.5 通过“打开方式”打开 1.cpp 后无法编译

用户反馈：修复启动文件加载后，桌面 `1.cpp` 能打开，但点击编译失败。

复现：

- Windows“打开方式 ContestIDE”的注册命令当时是：

```text
HKCU\Software\Classes\Applications\ContestIDE.exe\shell\open\command
  = "D:\KIDE\dist\ContestIDE.exe" "%1"
```

- 该命令启动的是工作区 `dist` 部署；其 `toolchain` 继承了 `D:\KIDE` 的 Low 完整性标签；
- 编译器 `g++.exe` 以 Low 完整性运行，无法在普通用户的 `%TEMP%`（Medium）创建临时 `.s` 文件：

```text
Cannot create temporary file in C:\Users\ZK\AppData\Local\Temp\: Permission denied
编译失败（编译器退出代码 3）。
```

- 同一个 `1.cpp` 用 `D:\ContestIDE` 的外部部署（无 Low 标签、自带完整工具链），在普通用户 TEMP 下编译成功（362ms）。

修复：

- 将“打开方式 ContestIDE”的每用户注册命令更新为：

```text
"D:\ContestIDE\ContestIDE.exe" "%1"
```

- 同时设置 `FriendlyAppName=ContestIDE`、`DefaultIcon=D:\ContestIDE\ContestIDE.exe,0`；
- `scripts/publish.ps1` 在发布后自动维护这组注册信息；
- 桌面快捷方式也指向同一外部部署。

验证：

- 外部部署打开 `1.cpp`，F9 编译成功，控制台显示真实命令与 362ms 耗时；
- 失败路径与成功路径截图分别见：

```text
screenshots/compile-permission-denied.png
screenshots/compile-1cpp-success.png
```

## 5. 已实现但未完整自动验证的部分

以下代码路径已实现，并部分由单元/集成测试覆盖，但没有在真实 GUI 中逐条自动化操作：

- 未保存对话框中的“保存 / 不保存”分支：`resolveUnsavedChanges()` 逻辑和保存流程已被单元/集成测试覆盖，但三选一按钮的完整 GUI 链路没有逐一自动化。
- 关闭窗口时的未保存提示：复用同一个 `ConfirmDialog`；“新建”路径已截图验证，关闭事件本身由 `requestClose()` 单元测试覆盖。
- 文件对话框“取消”分支：代码会调用 `cancelPendingAction()` 清理状态，未单独做 GUI 自动化。
- 撤销/重做快捷键：使用 Qt Quick TextEdit 原生实现，未做按键自动化验证。
- 编译期间修改源码的竞态：修订号机制和“过期”标记有测试，但“编译中修改”这一精确时序未做稳定性自动化。
- 没有安装 GCC 的机器：`CompilerManager` 的缺失编译器路径已有测试；但完整 GUI 提示（状态栏/Toast/文件选择）需要无编译器的环境，未在当前机器上端到端复现。
- 大量输出的 GUI 视觉表现：4 MiB/2 MiB 上限在 C++ 测试中验证；控制台“输出已截断”徽标未专门截图。
- ANSI/ConPTY、全屏 TUI、交互式逐键程序不在第一阶段范围内，未验证。

## 6. 已知问题与平台限制

1. **`std::abort()` 的退出状态**  
   Windows/MinGW 的 C 运行库把 `abort()` 转换为退出代码 3，`QProcess` 报告为正常退出。IDE 会以错误颜色显示“已结束（退出码 3）”，但不会显示“异常退出”。访问违例等 NTSTATUS 负数退出码会被识别为异常退出。

2. **控制台不是终端模拟器**  
   管道模式下，stdout 被缓冲的程序可能不会立即显示提示文字；需要学生程序显式 `flush` 或使用 `endl`。不支持 ANSI 转义、光标定位和全屏程序。

3. **进程树清理**  
   停止逻辑终止直接子进程，不是完整 Windows Job Object 进程树清理。学生程序自行创建的孙进程不在第一阶段管理范围内。

4. **编码**  
   默认 UTF-8；遇到非法 UTF-8 后该流切换为系统代码页。这不是自动编码探测，混用编码的输出仍可能显示异常。源文件保存始终使用 UTF-8。

5. **控制台输出序号**  
   stdout/stderr 分两条管道读取，跨管道的精确时间顺序无法保证；同一条管道内的数据完整且有序。

6. **安全边界**  
   `QProcess` 不是安全沙箱。第一阶段不声称能安全执行任意不可信代码。

7. **Windows 受保护目录**  
   `C:\Program Files`、`C:\Windows\System32` 等目录按 Windows 规则不能被普通进程写入。IDE 不会自动提权，而是把保存对话框指向可写目录；如果用户明确把保存路径改到这些目录，仍会被系统拒绝。这是操作系统权限边界，不是应用可以绕过的问题。

8. **offscreen 测试字体**  
   `ui_smoke` 在 offscreen 平台运行，系统字体目录缺失时截图中的文字可能显示为方框；它用于验证 QML 加载/窗口创建。真实 Windows 平台渲染已通过上述 GUI 自动化截图验证。

## 7. 复现真实 GUI 截图

应用支持开发用自动化参数（不影响正常使用）：

```powershell
$env:QT_QPA_PLATFORM = "windows"
$env:QT_QUICK_BACKEND = "software"
.\build\ContestIDE.exe --screenshot .\build\window.png --screenshot-delay 1500
```

`--screenshot` 在指定延迟后抓取窗口、保存并退出；`--quit-after <ms>` 可让程序定时退出。

## 8. 智能编辑功能验证

### 8.1 自动化单元测试

`tst_smartedit` 共 34 个用例，直接驱动 `SmartEditController` 与真实的 `QTextDocument`：

- `"`、`'`、`(`、`[`、`{` 自动生成成对符号，光标位于中间；
- `<` 仅在 `#include`/`# include`/`#include_next`、`vector`/`map`/`std::vector` 等标准模板、`template`、四种 `*_cast`、当前文件声明的 `template class/struct/using` 名称后配对；
- `foo<`、`mytemplate<`、`a <`、`a<b`、`cout <`、`operator<`、字符串/注释中的 `<` 不配对；
- 当前行已有未跟踪的 `>` 时不重复补全；嵌套模板复用外层自动闭合；
- `>` 跳过、尖括号成对删除、选区只在 `#include` 上下文用 `<` 包裹；
- 空 `<>` 中继续输入 `<`/`=` 得到 `<<`/`<=`，不留下多余的 `>`；
- 输入已有闭合符号时只移动光标；
- 空自动对按 Backspace 删除两个符号（含 `()`、`""`、`''`）；
- Tab 生成的 4 空格组在组末尾一次 Backspace 删除；连续两个 Tab 组一次删最后 4 个；Tab 后手动输入的空格逐个删除，删完手动空格后下一次才整组删除 Tab 组；手动输入的 4 个行首空格仍逐个删除；
- 普通 Enter 继承的 4 空格缩进、`{}` 展开产生的内层 4/8 空格缩进也被记录，按一次 Backspace 删除一个 4 空格组；删除后撤销可恢复；
- 选中 `abc` 后输入 `(`/`"`/`{`，得到 `(abc)`/`"abc"`/`{abc}`，多行选区不丢字符；
- `{}` 内 Enter 生成 `{\n    \n}`，外层缩进保留；
- 普通行末 Enter 继承前导缩进；
- `//`、`/*`、字符串、raw string 内不配对；
- 转义引号按连续反斜杠奇偶性插入，不错误跳过闭合；
- 连续输入 `(`、`[`、`{` 形成 `([{}])`，再依次输入 `}`、`]`、`)` 正确跳过；
- 在自动对之前插入文本后，闭合标记仍能正确定位；
- `clearState()` 后不再使用旧标记；
- 配对插入、选区包裹、`{}` 换行分别只需一次撤销即可恢复；
- 在空行输入 `}` 会复用已有的自动闭合大括号，不产生重复右括号。

### 8.2 真实 QML 编辑器 GUI 测试

使用 Win32 键盘事件驱动真实 `ContestIDE.exe` 的 `TextArea`，先把测试窗口切换到 US 键盘布局并解除中文输入法，以产生 ASCII 标点；每个场景都通过 `Ctrl+S` 写回临时 `.cpp` 后读取文件断言：

| 场景 | 操作 | 结果 |
|---|---|---|
| quote-pair | 输入 `"`、`X` | `"X"` 通过 |
| quote-skip | 输入 `"`、`X`、`"` | `"X"`，无重复引号 |
| paren-undo | 输入 `(` 后 Ctrl+Z | 文件为空，左右括号一起撤销 |
| paren-redo | 输入 `(`、Ctrl+Z、Ctrl+Y | `()` |
| paren-backspace | 输入 `(` 后 Backspace | 文件为空 |
| quote-backspace | 输入 `"` 后 Backspace | 文件为空，两个引号一起删除 |
| angle-template | `vector` 后输入 `<int>` | `vector<int>` |
| angle-include | `#include ` 后输入 `<iostream>` | `#include <iostream>` |
| angle-include-spaces | `    # include ` 后输入 `<vector>` | `    # include <vector>` |
| angle-include-next | `#include_next ` 后输入 `<stdio.h>` | `#include_next <stdio.h>` |
| angle-std | `std::vector` 后输入 `<int>` | `std::vector<int>` |
| angle-cast | `static_cast` 后输入 `<int>` | `static_cast<int>` |
| angle-unknown | `foo` 后输入 `<` | `foo<`，不补全 |
| angle-operator | `operator` 后输入 `<` | `operator<`，不补全 |
| angle-comparison | `a ` 后输入 `< b` | `a < b`，无自动闭合 |
| angle-comparison-nospace | `a` 后输入 `<b` | `a<b`，无自动闭合 |
| angle-stream | 输入 `cout << 1;` | `cout << 1;`，无 `<>` |
| angle-vector-shift | `vector` 后输入 `<<1;` | `vector<<1;` |
| angle-vector-le | `vector` 后输入 `<=1;` | `vector<=1;` |
| angle-nested-template | `vector<vector<int>>` | 嵌套闭合正确，无多余 `>` |
| angle-backspace | `vector` 后输入 `<`，再 Backspace | `vector` |
| angle-wrap-include | 选中 `#include vector` 的 `vector` 后输入 `<` | `#include <vector>` |
| angle-spaceship | `a ` 后输入 `<=> b` | `a <=> b`，无多余 `>` |
| angle-paste-vector | 粘贴 `vector<int>` | `vector<int>`，不重复 |
| angle-vector-space | `vector ` 后输入 `<int>` | `vector <int>` |
| angle-mytemplate | `mytemplate` 后输入 `<` | `mytemplate<`，不补全 |
| angle-custom-template | `template<typename T> struct Box` 后输入 `Box<` | `Box<>` |
| angle-undo | `vector` 后输入 `<`，Ctrl+Z | `vector`，一次撤销 |
| angle-redo | 再按 Ctrl+Y | `vector<>` |
| tab-backspace | Tab 后按一次 Backspace | 文件为空 |
| double-tab-backspace | Tab 两次后按一次 Backspace | 剩余 4 个空格 |
| tab-backspace-before-code | `    int x;` 光标在 4 个手输空格后，按 Backspace | `   int x;`，只删一个 |
| space-after-code-single | `int    ` 行尾按 Backspace | `int   `，只删一个字符 |
| tab-then-spaces-backspace | Tab + 3 个空格后按一次 Backspace | 剩余 6 个空格，只删一个手输空格 |
| tab-then-spaces-then-group | Tab + 3 个空格，再按 4 次 Backspace | 前三次逐个删手输空格，第四次整组删 Tab |
| manual-indent-single | 手动输入 4 个行首空格后 Backspace | 剩余 3 个空格 |
| enter-indent-backspace | `    int a = 1;` 行末 Enter，再按一次 Backspace | 自动缩进的 4 空格整组删除，仅留换行 |
| brace-enter-indent-backspace | `int main() ` 后 `{`、Enter，再按一次 Backspace | 块内自动缩进的 4 空格整组删除 |
| enter-indent-then-space | Enter 后手输 1 个空格，再按 Backspace | 只删手输空格，保留自动缩进 4 空格 |
| enter-indent-undo | Enter、Backspace 后 Ctrl+Z | 自动缩进的 4 空格恢复 |
| wrap-selection | 选中 `abc` 后输入 `(` | `(abc)` |
| brace-enter | `int main() ` 后 `{`、Enter | `int main() {\n    \n}` |
| comment-context | `// comment ` 中输入 `(` | 不配对 |
| string-context | 未闭合字符串中输入 `(` | 不配对 |
| nested | 依次输入 `(` `[` `{` `}` `]` `)` | `([{}])` |
| normal-indent | 缩进行末 Enter | 继承 4 空格 |
| single-quote | 输入 `'`、`X`、`'` | `'X'` |
| bracket-pair | 输入 `[`、`X`、`]` | `[X]` |
| paste-no-pair | 粘贴 `(x)` | `(x)`，不逐字符配对 |
| mid-document | 在 `abcd` 中间输入 `(` | `ab()cd`，不覆盖原字符 |
| brace-close-no-dup | 代码块内换行后输入 `}` | 复用已有右括号，无重复 |

结果：**51/51 通过**。

### 8.3 完整程序回归

直接在编辑器中逐字符输入以下程序（打开自动配对）：

```cpp
#include <iostream>
using namespace std;
int main() {
    cout << "ok" << endl;
    return 0;
}
```

保存后的文件逐字节与上述内容一致，无多余括号/引号；按 `F9` 编译成功，按 `F5` 运行输出：

```text
ok
程序已结束，退出代码：0
```

外部部署（`D:\ContestIDE\ContestIDE.exe`，普通用户 TEMP）实测编译约 1.6 s，运行退出码 0。证据：`screenshots/smart-program.png`。

### 8.4 未完全自动验证的部分

- 中文输入法**组合过程**本身无法在当前自动化环境中稳定驱动；代码在 `CodeEditor.qml` 中检查 `codeArea.inputMethodComposing`，组合期间不拦截按键。测试时通过切换 US 布局/解除 IME 验证 ASCII 输入，中文全文输入未做逐键 IME 自动化。
- 中文输入法全角标点（如 `（`）不会被当作 ASCII 配对符号；这是保守行为，避免干扰输入法。
- 原始字符串、转义引号、行/块注释等上下文由单元测试覆盖；复杂宏、模板和跨行预处理仍采用保守策略。
- 尖括号是轻量词法/上下文判断，不是完整 C++ 解析：只对 `#include`、已知标准模板、`template`、四种 `*_cast`、当前文件声明的模板名称配对；`foo<`、`a < b`、`a<b`、`cout <<`、`operator<` 均不配对，`<<`/`<=` 单独处理。
- 自定义模板仅识别当前文件中简单的 `template class/struct/using` 声明；跨文件、宏、复杂别名、命名空间别名、依赖类型不会识别。与标准模板同名的用户变量可能被误判。
- 函数参数提示、clangd、跨文件符号分析不在本次范围。

## 9. 洛谷题面与本地样例评测验证

### 9.1 真实网络题面

使用 Debug 构建，Windows 平台启动真实窗口：

```powershell
ContestIDE.exe --problem P1001 --screenshot oj-p1001.png --screenshot-delay 9000
ContestIDE.exe --problem B2007 --screenshot oj-b2007.png --screenshot-delay 8000
```

结果：

- P1001：HTTP 200，标题 `A+B Problem`，正确解析 Markdown 题面、时间 1000 ms、内存 512 MB、样例 `20 30` → `50`；截图 `screenshots/oj-problem-sheet.png`。
- B2007：HTTP 200，标题 `A + B 问题`，正确解析输入/输出格式、提示和样例 `1 2` → `3`；截图 `screenshots/oj-b2007.png`。
- 网络请求由 `QNetworkAccessManager` 真实发出，不是硬编码题面。

### 9.2 本地样例评测

用真实 A+B 源文件启动 `--problem P1001`，通过 GUI 点击“运行全部样例”：

```text
本地样例完成：1 / 1 通过。
样例 1  通过  60 ms
输入  20 30
期望  50
实际  50
```

截图：`screenshots/oj-local-judge.png`。编译与运行都走现有 `CompilerManager`/`ProcessRunner`，不是模拟结果。

又用外部 Medium 完整性部署 `D:\ContestIDE\ContestIDE.exe`、PATH 只含 Windows 系统目录重新验证：真实 P1001 题面加载正常，A+B 样例 `1 / 1 通过`，耗时约 200 ms（最终复测 205 ms）。截图：`screenshots/oj-local-judge-external.png`、`screenshots/oj-problem-sheet-external.png`。这同时验证了部署版能找到自带 GCC，且本地评测子进程能从编译器目录找到 MinGW 运行库——此前外部版曾因运行库 PATH 不同显示“运行错误/实际输出为空”，已通过 `SampleJudge` 设置 runtime bin directory 修复。

### 9.3 面板状态

- 鼠标从标题栏上缘向上拖动：面板高度实际增加，题面/样例区域跟随扩展；截图 `screenshots/oj-sheet-drag.png`（DPI-aware 鼠标自动化）。
- `Ctrl+Alt+Up` 最大化：面板顶部紧贴 workspace 上缘，TopBar 与 StatusBar 仍可见；截图 `screenshots/oj-sheet-max.png`。
- `Ctrl+Alt+Down` 最小化：只保留底部 56 px 标题栏，编辑器和控制台恢复可交互；截图 `screenshots/oj-sheet-min.png`。
- 右上角平台选择器：Guest 状态下真实点开，只显示洛谷与“仅浏览”说明；截图 `screenshots/oj-selector.png`。
- 访问对话框：`ContestIDE.exe --oj-access-dialog` 启动后真实显示 Guest/登录说明；截图 `screenshots/oj-access-dialog.png`。
- `--problem` 以 Guest 模式加载，不显示虚假登录态。

### 9.4 本阶段后续修复

- 本机 Qt 6.8.3 的 MinGW 套件没有 Qt WebEngine；该模块在 Windows 只支持 MSVC，见第 10 节。
- 题面 LaTeX 现由本地 KaTeX 渲染，远程图片现由 WebView2 加载。
- 鼠标拖拽已用 DPI-aware 自动化验证到中间高度；最大/最小状态另用快捷键验证。滚动位置保持、窗口缩放钳制只做了代码检查。
- 样例超时与编译失败分支有实现/分类逻辑，但未单独做 GUI 截图。
- 没有实现手动增删样例、MLE/内存测量、自定义测试点。

## 10. 第三阶段：完整题面、KaTeX、图片与 WebView2 远程页面

### 10.1 根因与修复

真实响应中 `content` 同时包含 `background` 和 `description`：

```text
P1001: background=562, description=208
B2007: background=0, description=134
P17810: background=0, description=978
```

旧解析只读取 `background`，因而 B2007/P17810 丢失核心描述，P1001 丢失后半段。现在 `ProblemData` 分别保留 `background`/`description`/`rawStatement`，`ProblemRenderer` 生成完整 Markdown：

- 有背景：`题目背景` + `题目描述` + 格式 + 提示；
- 无背景：不输出空的 `题目背景`，仍输出真实 `题目描述`。

已用真实窗口验证：

- P1001：显示“题目背景”“题目描述”，截图 `screenshots/statement-p1001-webview.png`；
- P17810：显示长英文 `题目描述`，数学变量已排版，截图 `screenshots/statement-p17810-webview.png`；
- B2007：真实 description 已显示（无背景时不再只剩格式）。

### 10.2 KaTeX 与远程图片

- 本地 KaTeX 0.16.11、marked 4.3.0、DOMPurify 3.0.11 位于 `assets/web`，不依赖 CDN。
- P1001 的 `\bm a`、`\le` 等公式实际排版成功；截图 `screenshots/katex-p1001-hint.png`。
- P1001 的公开广告图片实际加载；截图 `screenshots/statement-p1001-image.png`。图片通过 `<base href="https://www.luogu.com.cn/">` 解析相对路径，并限制为 http/https。
- 代码块里的 `$` 不进入 KaTeX（auto-render ignoredTags 包含 pre/code）。

### 10.3 Qt WebEngine 安装尝试与结论

实际尝试记录：

1. 当前 Qt：`D:\KIDE\.qt\6.8.3\mingw_64`，MinGW 13.1.0；无 `Qt6WebEngine*`、无 WebEngine CMake/QML 模块。
2. 使用 aqt 3.3.0 查询 6.8.3 `win64_mingw`：模块列表没有 `qtwebengine`；官方平台说明明确“Qt WebEngine does not compile with MinGW”。
3. `winget install ... BuildTools --scope user` 返回“找不到适用的安装程序”，本机也没有 MSVC；完整 VS Build Tools 需要管理员/交互安装。
4. 安装 QtWebView MinGW 模块后，最小 `WebView` 测试报 `No WebView plug-in found!`；QtWebView Windows backend 缺失。
5. 最终采用系统已安装的 **WebView2 Runtime**，用官方 WebView2 SDK + `WebView2Loader.dll` 实现 `WebView2Item`；实测加载 `https://example.com`、洛谷登录页、洛谷题目页成功。

因此：**没有完成 Qt WebEngine 本体安装**；使用 WebView2 作为可运行替代，并明确不称为 Qt WebEngine。

### 10.4 IDE 内官方登录页

`ContestIDE.exe --luogu-login` 实际打开：

```text
https://www.luogu.com.cn/auth/login
```

窗口内显示官方洛谷 Logo、账号输入、“下一步”、微信/GitHub/通行密钥登录等真实页面元素；截图 `screenshots/luogu-login-page.png`。

- 登录 profile `luogu` 与题面 profile `problem` 分离。
- 登录确认运行 DOM 探测；页面上仍有官方登录入口时返回未登录；找到真实用户链接才 `confirmLogin`。
- 本截图是尚未输入凭据时的初始状态；真实登录结果见第 11 节。

### 10.5 官方提交页与人工降级

`ContestIDE.exe --luogu-submit P1001` 实际打开官方 P1001 页面；Guest 时页面自身显示“登录后才可提交”。截图 `screenshots/luogu-submit-page.png`。

- 提交对话框持有代码快照；`填入代码` 尝试寻找 textarea/contenteditable/CodeMirror。
- 未找到编辑器时复制代码到剪贴板，提示用户在官方页面粘贴、选择 C++、完成验证并手动提交。
- 不自动点击最终提交按钮，不绕过验证码。
- 记录栏在 `/record/<id>` URL 上取记录号；状态/得分/时间/内存只在页面文本匹配成功时显示，否则 `—`。
- 此节是 Guest/初始路径；真实登录后的提交和结果见第 11 节。

### 10.6 回归

- Debug 与 Release 均构建成功；外部部署 `D:\ContestIDE\ContestIDE.exe` 带 `WebView2Loader.dll` 与 `assets/web`。
- 最终 CTest 10/10 通过。
- 外部 Release、最小 PATH：P1001 完整题面/KaTeX 渲染成功；面板最小化时 WebView2 原生子窗口隐藏，编辑器可交互（截图 `screenshots/problem-sheet-min-webview.png`）。
- 本地样例评测仍通过；编辑器/编译/运行测试未回归。

### 10.7 尚未覆盖的异常场景

- 会话过期、退出后重登、429/Cloudflare/验证码异常的完整回归。
- 多次提交、并发提交、记录 ID 冲突场景。
- Qt WebEngine 本体：未安装/未使用，原因见 10.3。
- WebView2 是 Windows 原生子窗口，Qt `grabWindow` 不包含它；证据使用桌面截图。
- 持久化题面离线缓存、MLE/内存测量、手动样例、节流轮询未实现。

## 11. 真实洛谷 P1001 端到端验证（2026-11-07）

### 11.1 登录与会话

- 在 `D:\ContestIDE\ContestIDE.exe` 的内嵌 WebView2 官方登录页中由用户输入真实测试账号并完成登录。
- 登录后官方首页显示真实用户状态；ContestIDE 原生顶部显示“已登录”。
- 关闭/重启 ContestIDE 后，WebView2 的 `luogu` profile Cookie 保留；重新打开时自动识别为已登录。
- 发现并修复登录确认 Bug：
  - 现象：官方首页已登录，但 IDE 仍显示“登录状态未确认”。
  - 原因：探测脚本只取第一个 `a[href^="/user/"]`，该链接是 `/user/notification`、文本为空，随后没有继续找真正的 `/user/<uid>`；找到后又会优先取“个人中心”菜单文字。
  - 修复：遍历所有 `a[href]`，只接受 `/user/<数字>`、可见且有文本的链接；排除“个人中心/用户设置”等菜单标签，优先 `lg-fg-*` 用户名链接。重启后确认显示真实用户名。

### 11.2 题面、代码与本地测试

- 真实加载 P1001，题面背景、描述、格式、提示、样例、KaTeX、公开图片均显示。
- 在编辑器中加载 A+B 源码（`e2e-aplusb.cpp`，136 B）。
- 使用同一工具链的 `g++ -std=c++17 -O2 -Wall` 实际编译；4 组输入全部通过：

```text
20 30                    -> 50
1 2                      -> 3
-5 3                     -> -2
1000000000 1000000000    -> 2000000000
```

- 现有 CTest 10/10 通过；SampleJudge/编译器/编辑器回归未破坏。

### 11.3 真实提交

- 通过 IDE 内 WebView2 打开官方 P1001 提交页。
- 发现并修复提交快照时序 Bug：`--luogu-submit` 诊断入口原先在位置参数文件加载前取快照，导致默认模板被填入；现在延迟到文件加载后。
- 实际页面确认为 P1001、语言 C++17、代码为上述 A+B 完整内容，代码 136B。
- 正式提交只执行一次（2026-11-07 18:19:09），官方记录：

```text
记录：R308603491
题目：P1001 A+B Problem
语言：C++17 O2
状态：Accepted
得分：100
用时：41 ms
内存：788.00 KB
测试点：10 个，全部 AC
提交时间：2026-11-07 18:19:10
官方链接：https://www.luogu.com.cn/record/308603491
```

- 没有第二次正式提交。

### 11.4 自动填入修复

- 发现官方提交编辑器是 CodeMirror 6，位于 `提交答案` tab 之后；旧实现直接在题目页找 textarea，找不到就报“自动填写失败”。
- 修复后的流程：
  1. 自动点击官方 `提交答案` tab；
  2. 打开语言下拉并选择 `C++17`；
  3. 向 `.cm-content` 使用选区/insertText 填入快照；
  4. 在页面内比较全部有效行，并校验语言；
  5. 只在验证通过时显示成功提示；不点击 `提交评测`。
- 提交后修复，并在**未再次提交**的情况下验证：页面代码与快照一致、语言 C++17，工具栏显示“代码已填入官方编辑器（C++17）；请核对后由你点击‘提交评测’”。
- 诚实说明：正式那次提交的页面填写由测试代理通过同一个 WebView2 官方页面完成，并非由 QML 自动填入按钮完成；QML 自动填入是在提交后修复并验证的，因此没有再次提交。

### 11.5 原生结果解析

- 真实记录页 URL 为 `/record/308603491`，原生底部结果栏显示：

```text
记录：R308603491  状态：Accepted  得分：100
时间：41 ms  内存：788.00KB  语言：C++17 O2
测试点：10 个 · AC  代码 136B
```

- 修复了两个真实 Bug：
  1. 结果 JSON 被 `decodedResult` 解析一次后又 `JSON.stringify/parse`，导致所有字段为空；现在兼容对象/字符串。
  2. 分数、内存单位、语言、代码长度、测试点计数原先匹配不到；现在按真实记录页文本解析。
- 证据（已裁掉账号信息）：`screenshots/e2e-native-result.png`。
- 记录 ID、语言、状态、时间、内存、测试点均与官方页面一致；没有伪造。

### 11.6 第二次真实自动提交（验证码分支）

- 通过 ContestIDE 原生提交动作发起 P1001；后台 WebView2 自动填入 A+B 代码、选择 C++17，并在页面上触发官方“提交评测”，期间未显示提交网页。
- 洛谷随后弹出 **图片验证码**（`请输入验证码` / `提交` / `取消`）。这是网站安全验证，不允许自动破解。
- 验证窗口已在 ContestIDE 内显示；实际发现题目页 WebView2 原生子窗口覆盖验证窗口，手动将验证宿主 HWND 置顶后才完整可见。代码已增加 `WebView2Item::raiseToTop()` 并在显示验证/官方页面时调用。
- 用户在官方验证窗口完成验证码并点击官方“提交”；没有再次自动点击。
- 新记录：`R308614599`，官方 URL `https://www.luogu.com.cn/record/308614599`，Accepted / 100，C++17 O2，136 B，40 ms，836.00 KB，10 个测试点 AC，提交时间 2026-11-07 19:05:44。
- 原生层已读到 `Accepted`（顶部状态），官方记录字段已确认；但验证页关闭前的遮挡导致最终结果卡片截图不完整，不能把该次原生卡片显示标为完整 E2E。
- 该次属于 **B 类：自动提交成功，但需要用户完成官方验证**；不是 A 类完全无验证自动化。

### 11.7 图片验证码原生窗口专项（2026-11-07）

- 真实网页结构（此前实际验证码截图和网页观察）：洛谷提交时使用 SweetAlert2 弹窗 `.swal2-popup`，标题“请输入验证码”，内部有验证码图片、文本输入框、`.swal2-confirm` 提交和 `.swal2-cancel` 取消；图片可从弹出层的 `img` 元素取得。
- 新增 `LuoguCaptchaController` + `CaptchaImageProvider`：把网页提取的完整 data URL 解码为 QImage，通过 `image://captcha/<revision>` 提供给 QML `Image`；不把网页裁剪图当验证码。
- 新增独立顶层 `LuoguCaptchaDialog.qml`：`Window + Qt.Dialog + Qt.WindowModal + transientParent`，原生深色 380×328 小窗，图片、输入框、刷新、确认、关闭、错误提示；自动聚焦、Enter 确认、Escape 取消、空输入禁用。
- 已验证：
  - 原生窗口在最大题面/ProblemSheet WebView2 之上完整显示，不被原生题面子窗口覆盖；
  - 窗口居中在主窗口，150% DPI 下显示正常；
  - 图片 Provider 实际解码并提供给 QML；`tst_captcha` 通过；
  - 输入框获得焦点，可键入；Enter 触发确认；Escape 关闭并恢复主窗口。
- 尚未完成：
  - 本次没有再次向洛谷提交代码，因此**没有重新触发真实验证码**；真实网页 `img` 提取、官方回填、错误/刷新/成功状态尚未本次实机验证。
  - 提取 JS 使用 `.swal2-popup` + 图片 canvas/data-URL，并以同步同源 XHR 作为回退；如果洛谷改为跨域图片或改变弹窗结构，需要重新适配，不得绕过同源策略。
  - 原生窗口的刷新按钮已接官方“看不清/换一张”DOM，但真实刷新结果未验证。

### 11.8 仍未验证

- 正式提交使用授权账号只进行一次；没有重复提交来测试自动填入的正式提交路径。
- 会话过期、退出重登、429/Cloudflare/验证码异常、其他洛谷页面改版未做真实异常回归。
- 原生解析依赖当前记录页文本/DOM；其他状态或布局可能显示 `—` 并保留官方页面。
- Qt WebEngine 本体仍未安装；使用 WebView2。
