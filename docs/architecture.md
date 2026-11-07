# ContestIDE 架构说明（第一阶段）

## 1. 设计目标

ContestIDE 的第一阶段只交付一条可靠链路：

```text
QML 编辑器 → DocumentManager → 编译快照 → g++（QProcess）→ 可执行文件
                                      ↓
                               ProcessRunner（QProcess）
                                      ↓
                        stdout / stderr / stdin → 内置控制台
```

因此架构遵循以下原则：

1. **业务逻辑全部在 C++**：文件、进程、状态机、临时目录、编码处理不放进 QML。
2. **QML 只负责表现和交互**：布局、动画、按钮状态、对话框、输入框。
3. **单一协调入口 + 编辑器本地助手**：QML 的业务请求只经过 `AppController`；`SmartEditController` 是仅处理编辑器文本事务的本地助手，不接触文件、编译或进程。
4. **明确的职责边界**：编辑、编译、运行、工具链探测彼此独立，通过信号协作。
5. **可替换性**：QML `TextArea` 只是 MVP 编辑器；未来可以替换成自定义 `QQuickItem`，文件/编译/运行逻辑不受影响。
6. **不伪造任何执行结果**：编译使用真实 GCC，运行使用真实子进程，状态来自 `QProcess` 的退出码和退出状态。

## 2. 分层

```text
┌─────────────────────────────────────────────────────────────┐
│ QML / Qt Quick                                              │
│  Main.qml  TopBar  CodeEditor  ConsolePanel  StatusBar       │
│  Theme.qml  ActionButton  Toast  ConfirmDialog  ThinScrollBar│
└───────────────────────────┬─────────────────────────────────┘
                            │ Q_PROPERTY / signals / Q_INVOKABLE
┌───────────────────────────▼─────────────────────────────────┐
│ AppController（唯一 QML 后端门面）                           │
│  文档生命周期 · 未保存确认 · 编译快照 · 运行协调 · 控制台     │
└──────┬────────────────┬──────────────────┬──────────────────┘
       │                │                  │
┌──────▼──────┐  ┌──────▼────────┐  ┌──────▼──────────┐  ┌──────────────┐
│ Document    │  │ Compiler      │  │ ProcessRunner   │  │ Toolchain    │
│ Manager     │  │ Manager       │  │                 │  │ Locator      │
└─────────────┘  └──────┬────────┘  └──────┬──────────┘  └──────────────┘
                        │ QProcess         │ QProcess
                        ▼                  ▼
                    g++.exe            学生程序 .exe
```

辅助模块：

- `CppHighlighter`：依附 `QTextDocument` 的语法高亮。
- `SmartEditController`：编辑器级自动配对、闭合跳过、成对删除、选区包裹、`{}` 换行缩进；使用 `QTextCursor` 编辑块，不替换整篇文档。
- `LineNumberGutter`：从 `QTextDocument` 布局绘制行号的 `QQuickPaintedItem`。
- `Utf8StreamDecoder`：有状态的 UTF-8/系统编码解码器。
- `ProcessPlatform`：Windows 下 `CREATE_NO_WINDOW`、PATH 注入、异常退出码识别。
- `Palette.h` / `Theme.qml`：分别集中管理 QTextDocument 与 QML 的颜色。

## 3. 对象所有权与生命周期

`main.cpp` 中：

```text
AppController controller;       // 先构造
QQmlApplicationEngine engine;   // 后构造
```

析构顺序相反：engine 先销毁，AppController 后销毁。因此：

- QML 窗口和 `QQuickTextDocument` 先销毁；
- `AppController` 中的 `QPointer<QQuickTextDocument>` 自动变为空；
- `CppHighlighter` 的 parent 是 `QTextDocument`，随文档销毁；
- `QProcess` 的 parent 是对应管理器，管理器析构时确保杀掉仍在运行的进程。
- `SmartEditController` 在 `main.cpp` 中位于 `AppController` 之后、`QQmlApplicationEngine` 之前构造；QML 文档销毁时 `CodeEditor` 的 `Component.onDestruction` 调用 `SmartEdit.detach()`，其 `QPointer<QTextDocument>` 不会悬空。

`AppController` 以值成员持有四个管理器，管理器不设 QObject parent，依靠值语义析构；信号连接使用 `this` 作为上下文。临时目录由 `std::unique_ptr<QTemporaryDir>` 管理，`shutdown()` 在 `aboutToQuit` 时终止子进程并删除临时目录。

## 4. QML 与 C++ 的契约

### 4.1 注册方式

- `qmlRegisterSingletonInstance("ContestIDE.Backend", 1, 0, "App", &controller)`
- `qmlRegisterSingletonInstance("ContestIDE.Backend", 1, 0, "SmartEdit", &smartEdit)`
- `qmlRegisterType<LineNumberGutter>("ContestIDE.Widgets", 1, 0, "LineNumberGutter")`
- QML 模块本身由 `qt_add_qml_module(ContestIDE URI ContestIDE ...)` 管理，`Main.qml` 使用 `loadFromModule("ContestIDE", "Main")` 加载。

QML 文件通过 `import ContestIDE 1.0` 访问同模块的 `Theme` 和组件，通过 `import ContestIDE.Backend 1.0` 访问 `App`。

### 4.2 文本同步（重点）

这是最容易破坏光标/撤销历史的地方，因此采用**单向事件**，不使用双向绑定：

- 用户输入：`TextArea.text` 是唯一实时文本源；每次变化调用 `App.updateSource(text)`。
- 打开/新建：`AppController` 发出 `contentReplaced(QString)`；QML 的 `Connections` 收到后**一次性赋值** `codeArea.text = text`。
- 绝不存在 `text: App.sourceText` 这样的绑定，因此输入一个字符不会重新赋值整段文本，光标和撤销栈保持稳定。
- `DocumentManager::updateFromEditor()` 对相同文本直接返回，防止 `contentReplaced` 触发的二次通知造成循环。
- `AppController::sourceText` 属性的 `NOTIFY` 只用于“整篇替换”场景；QML 在启动时读取一次，之后只通过替换信号更新。

### 4.3 控制台文本

控制台不是双向绑定，也不使用 QML 拼接字符串：

- QML `ConsolePanel` 把只读 `TextArea` 的 `textDocument` 交给 `AppController::attachConsole()`。
- C++ 在 `QTextDocument` 上使用 `QTextCursor` 插入带颜色的文本片段（stdout、stderr、编译信息、状态提示不同颜色）。
- 同时维护一份有界的纯文本镜像 `consoleText`，用于测试和未来的导出功能。
- QML 通过 `consoleAppended` 信号自动滚动到底部（用户已向上滚动时不强制跟随）。

### 4.4 智能编辑（SmartEditController）

`SmartEditController` 是 QML 编辑器与 `QTextDocument` 之间的文本事务层，不参与文件保存、编译或运行：

- `main.cpp` 将独立的 `SmartEditController` 注册为 `ContestIDE.Backend` 的 `SmartEdit` 单例；
- `CodeEditor.qml` 在 `Component.onCompleted` 中把 `codeArea.textDocument` 交给 `App.attachEditor()` 和 `SmartEdit.attach()`；
- `Keys.onPressed` 只在没有 Ctrl/Alt/Meta、且 `inputMethodComposing` 为假时转发单字符输入、Backspace、Enter；
- C++ 直接操作该 `QTextDocument`：`QTextCursor` + `beginEditBlock()/endEditBlock()` 完成插入、包裹、删除和换行，因此一次补全/包裹/缩进是一个撤销事务；
- QML 根据返回的 `{handled, cursorPosition, selectionStart, selectionEnd}` 设置光标或选区；不重新赋值 `TextArea.text`，不重新加载文档；
- 自动生成对的记录使用两个 `QTextCursor` 位置，随文档插入/删除/粘贴/撤销自动移动；每次使用前检查对应字符仍然存在，失效记录直接丢弃；
- 轻量上下文扫描器识别普通代码、字符串、字符字面量、行注释、块注释和 `R"(...)"` 原始字符串；转义引号按连续反斜杠奇偶性判断；
- 尖括号使用轻量词法/上下文判断：`#include`/`# include`/`#include_next`、`template`、`static_cast`/`dynamic_cast`/`reinterpret_cast`/`const_cast`、已知标准库模板名称、以及当前文件通过 `template class/struct/using` 声明的名称才配对；未知 `foo<`、比较、流/左移、`operator<` 不配对；在空 `<>` 中输入 `<`/`=` 会删除自动闭合，得到 `<<`/`<=`；
- 选区包裹使用原始选区端点，保留多行文本，包裹后保持内部文本选中；
- Tab 键通过 `handleTab()` 插入 4 个空格，并用 `QTextCursor` 记录该 Tab 组；普通 Enter 和 `{}` 展开产生的自动缩进也通过 `recordIndentGroups()` 记录成 4 空格组。Backspace 只在光标恰好位于有效缩进组末尾时整组删除。手动输入的空格没有记录，仍交给 `TextArea` 逐个删除。组删除在单个编辑块内完成，一次撤销可恢复。

`SmartEditController` 不实现语义补全、跨文件分析或 clangd。上下文的复杂/不确定情况采用保守策略：不自动配对，交给 `TextArea` 默认输入。

## 5. 文档模型

`DocumentManager` 负责单文件编辑：

- `m_text` / `m_filePath` / `m_modified` / `m_revision`。
- `m_revision` 每次内容或整篇替换递增，是“编译快照是否过期”的唯一依据。
- 读取时：
  - 识别并暂时移除 UTF-8 BOM；
  - 以 `QStringDecoder` 做合法 UTF-8 解码；非法时回退到系统代码页；
  - 统一 `\r\n`/`\r` 为 `\n` 存入内存，并记录原始行尾风格；
  - 保存时按原风格恢复换行和 BOM。
- 保存使用 `QSaveFile` 原子写入，失败时将 `QFileDevice::errorString()` 原样上报。
- `filePath`、`fileName`、`modified` 通过属性通知状态栏；内容变化不触发整篇替换信号。

## 6. 编译流程

### 6.1 快照而不是直接覆盖源文件

用户可能在没有保存的情况下点击“编译”，因此不能直接写回用户文件。每次编译都会：

1. 在会话临时目录 `%TEMP%/ContestIDE-XXXXXX/src/` 写入 `<basename>.cpp`；
2. 以快照所在目录为编译工作目录，源文件名使用相对路径，使 GCC 诊断显示为 `main.cpp:5:5: error:` 而不是一串临时绝对路径；
3. 若当前文档已有保存路径，追加 `-I<源文件目录>`，保证 `#include "..."` 能找到同目录头文件；
4. 输出到 `%TEMP%/ContestIDE-XXXXXX/build/<basename>-r<revision>-<serial>.exe`。

会话目录结构：

```text
%TEMP%/ContestIDE-XXXXXX/
├── src/       编译快照
├── build/     每次编译生成的可执行文件
└── work/      未保存文档运行时的工作目录
```

程序的工作目录：

- 文档已保存 → 使用源文件所在目录，便于读取同目录的 `input.txt` 等相对路径文件；
- 文档未保存 → 使用会话的 `work/` 目录。

### 6.2 CompilerManager

- 只持有一个 `QProcess`，编译期间再次 `compile()` 返回 `false`，从源头阻止重复编译。
- 参数以 `QStringList` 传给 `QProcess::start(program, arguments)`，不经过 shell，因此空格/中文路径和命令注入都不会成为问题。
- 编译配置集中在 `CompileSettings.h`：当前为 `-std=c++17 -O2 -Wall`。
- 合并 stdout/stderr（`MergedChannels`），保持 GCC 诊断顺序。
- 结束判定：
  - 用户取消 → `Canceled`；
  - 120 秒超时 → `Failed`；
  - 进程启动失败/异常终止 → `Failed`；
  - 退出码非 0 → `Failed`；
  - 退出码 0 但输出文件不存在或大小为 0 → `Failed`；
  - 否则 `Success`。
- 编译耗时来自 `QElapsedTimer`，不是模拟值。
- 子进程启动前把 g++ 所在目录 prepend 到 PATH，解决 MinGW 不在系统 PATH 时 `cc1plus` 找不到 DLL 的问题。

### 6.3 工具链发现

`ToolchainLocator` 的搜索顺序是：

1. 用户手动配置的路径；
2. `CONTESTIDE_GPP` 环境变量；
3. 应用目录本身及其 6 级祖先目录中的 `toolchain/bin`、`compiler/bin`、`mingw64/bin`、`.qt/Tools/mingw*`、`Tools/mingw*`、`Qt/Tools/mingw*`；
4. 当前 Qt 安装相对位置的 `Tools/mingw*`；
5. 常见 MinGW-w64 安装目录；
6. 系统 `PATH`。

第 3 条是为部署场景准备的：`dist/ContestIDE.exe` 部署后，`QLibraryInfo` 的 Qt 前缀会变成 `dist`，原先基于开发期 Qt 前缀的相对搜索失效；向上查找祖先目录仍然可以定位项目内的 `.qt/Tools/mingw1310_64`。找到编译器后，其 `bin` 目录会被注入编译进程和执行进程的 `PATH`，保证 `cc1plus` 以及学生程序依赖的 MinGW 运行库可用。

### 6.4 修订号与自动运行

`AppController` 保存：

- `m_buildRevision`：最近一次成功编译对应的文档修订号；
- `m_executablePath`：最近一次成功编译的可执行文件。

`buildFresh = 编译成功 && 编译修订号 == 当前文档修订号`。

- 点击“运行”时若 `buildFresh` 为真，直接执行；
- 否则自动重新编译；
- 编译过程中源码被修改，编译完成时修订号不匹配，自动运行会被取消并提示用户；
- 编译失败不会执行旧的可执行文件（编译开始时就会清空 `m_executablePath` 与成功标志）。

## 7. 运行流程

`ProcessRunner`：

- `start(program, args, workingDirectory)` 启动真实 exe；
- `sendInput(text)` 将文本以 UTF-8 编码并附加换行写入 stdin；
- stdout/stderr 分别增量解码后进入一个按到达顺序排列的 `QVector<OutputChunk>`；
- 一个 40ms 单次定时器批量 flush，避免每个小数据包都触发 QML 重绘；
- 4 MiB 字符上限，超过后丢弃后续输出并只排队一次明确提示；
- `stop()` 先 `terminate()`，约 1.2 秒后仍存活则 `kill()`；
- 退出判定：
  - 用户停止 → `Stopped`；
  - `CrashExit` 或 Windows NTSTATUS 异常退出码（负数）→ `Failed`；
  - 否则 `Finished`，并保留真实退出码。

`AppController` 将运行结果写入控制台：

- 正常结束：`程序已结束，退出代码：N`；
- 崩溃：`程序异常退出（退出代码：N）`；
- 用户停止：`程序已被用户停止。`；
- 启动失败：`程序启动失败：<QProcess::errorString()>`。

若程序输出末尾没有换行，结束提示会先补一个换行，避免出现 `output程序已结束` 的粘连。

## 8. 状态机

### 编译

```text
Idle ──compile()──> Compiling ──成功──> Success
                        │
                        ├──退出码非零/无 exe/超时──> Failed
                        └──用户取消──────────────> Canceled
```

UI 层另外区分：

- `Compiling`：按钮禁用、顶部进度线动画、控制台标题显示“编译中…”；
- `Success` + 当前修订号匹配：状态栏绿色“编译成功”；
- `Success` + 修订号不匹配：黄色“编译成功（已过期）”；
- `Failed`：红色。

### 运行

```text
Idle ──start()──> Starting ──started──> Running ──正常退出──> Finished
                                             │
                                             ├──崩溃/异常码──> Failed
                                             └──stop()───────> Stopped
```

启动失败进入 `Failed`，通过 `startFailed` 与正常结束区分。

## 9. 错误处理策略

| 场景 | 处理 |
|---|---|
| 未安装/找不到 g++ | 状态栏提示 + 点击选择 + 编译时明确错误 |
| g++ 路径错误 | 编译前检查可执行性，启动失败也上报 `QProcess` 错误 |
| 语法错误 | 原样展示 GCC 诊断，编译失败不进入运行 |
| 编译器进程无法启动 | `FailedToStart` → 失败状态 + 真实 `errorString()` |
| 编译器非零退出 | 展示真实诊断与退出码 |
| 退出码 0 但无 exe | 检查文件存在且非空，判为失败 |
| exe 无法启动 | `startFailed`，不会显示为正常结束 |
| 程序正常/非零退出 | 分别显示退出码；非零以错误色提示 |
| 程序崩溃 | `CrashExit`/NTSTATUS 负数退出码 → 异常退出 |
| 无限循环 | UI 不阻塞，用户可停止 |
| 持续大量输出 | 4 MiB / 2 MiB 双层上限 + 明确提示 |
| 编译期间修改源码 | 修订号不匹配 → 结果标记过期、取消自动运行 |
| 连点编译 | `CompilerManager` 拒绝第二次启动 |
| 编译中点击运行 | 排队自动运行，编译成功后按修订号决定 |
| 运行中关闭 IDE | `aboutToQuit` 停止子进程并清理临时目录 |
| 未保存时新建/打开/关闭 | QML 三选一对话框 → 保存/不保存/取消 |
| 取消文件对话框 | 清理 pending 状态，不改文档 |
| 保存失败 | `QSaveFile` 错误原因显示在状态栏/Toast/控制台 |
| 含空格/中文路径 | 全部使用 `QString`、QUrl 参数和参数数组，不拼 shell 命令 |
| 中文输出/跨读取边界 | 有状态 `QStringDecoder` 增量解码 |
| 空行输入 | 发送一个 `\n`，不忽略 |
| 输出无结尾换行 | 结束提示前自动补换行 |
| 读取输入前输出提示 | 如实展示；若 stdout 被缓冲未刷新，在 README 记录限制 |

## 10. 视觉系统

- `Theme.qml` 是 QML 侧唯一颜色/间距/圆角/时长来源。
- QTextDocument 侧的语法高亮和控制台颜色集中在 `Palette.h`，与 `Theme.qml` 数值保持一致。
- 所有可重复交互元素（按钮、滚动条、对话框、Toast）均组件化。
- 动画仅使用 `ColorAnimation`、`NumberAnimation`、`Behavior`，时长 80–180ms，不使用业务逻辑依赖动画结束。
- 行号由 C++ 基于 `QTextDocument` 的 `blockBoundingRect()` 与 `QTextLine::ascent()` 绘制，避免复制文本，也能正确处理含中文字体的行高差异。

## 11. 扩展点

| 未来能力 | 现有边界 |
|---|---|
| clangd / LSP | `CppHighlighter`、`DocumentManager` 与编辑器 QML 分离；可新增 LSP 客户端，通过 AppController 暴露诊断 |
| 自定义编辑器 | `CodeEditor.qml` 可替换，`DocumentManager` / 编译 / 运行无需改动 |
| 评测系统 | 在 `ProcessRunner` 外包 `JudgeManager`，复用输入输出与退出状态接口 |
| ConPTY 终端 | `ProcessRunner` 只暴露状态/输出/输入接口，可替换内部实现 |
| 算法可视化 | `Main.qml` 的 SplitView 可加入新面板；Theme/组件体系可复用 |
| 多文件项目 | `DocumentManager` 的单文件模型可扩展为文档集，编译请求已按“源文件 + 工作目录 + 附加参数”建模 |

## 12. 有意不做的内容

第一阶段明确不实现：多标签、项目系统、LSP、调试器、评测系统、完整终端、网络、账户、插件、自动更新。这些能力的预留方式是在模块边界留出清晰接口，而不是提前写空实现。
