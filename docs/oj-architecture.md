# 洛谷题面、WebView2 与本地评测架构

本文记录 KIDE 第三阶段的在线题库链路。当前环境无法使用 Qt WebEngine，实际内嵌浏览器为 Windows Edge WebView2；这与 Qt WebEngine 是不同依赖，最终报告不把它称为 WebEngine。

## 1. 分层

```text
QML ProblemSheet
  ├── OJSelector / OJAccessDialog
  ├── OJManager ................ QML façade, auth state, problem metadata
  │     ├── LuoguProvider ...... ID/URL validation
  │     ├── LuoguProblemProvider + QNetworkAccessManager
  │     ├── ProblemRenderer .... Markdown -> sandboxed HTML (JSON payload)
  │     └── SampleJudge ........ existing CompilerManager/ProcessRunner
  ├── WebView2Item ............. native Edge WebView2 child window
  │     └── assets/web/problem.html
  │           ├── marked        Markdown
  │           ├── DOMPurify     sanitize
  │           └── KaTeX         math + local fonts
  └── LuoguBrowserDialog
        └── WebView2Item profile "luogu" (separate from "problem")
              └── official https://www.luogu.com.cn pages
```

题面 profile 与登录 profile 的用户数据目录不同。题面页不会获得登录 Cookie；登录页只允许 HTTPS `*.luogu.com.cn` 导航。

## 2. 完整题面字段

洛谷实际把正文分成独立字段：

```json
{
  "content": {
    "background": "...",
    "description": "...",
    "formatI": "...",
    "formatO": "...",
    "hint": "..."
  }
}
```

`ProblemData` 保留：

- `background`
- `description`
- `statementMarkdown`
- `rawStatement`
- `inputDescription` / `outputDescription` / `hint`
- `samples`、`timeLimitMs`、`memoryLimitMB`

`buildMarkdown()` 按 `题目背景`（仅非空）、`题目描述`、`输入格式`、`输出格式`、`提示` 拼接。B2007 没有 background，所以不会出现空的“题目背景”；P1001 同时显示背景和描述。P17810 已实际验证只存在 description 时仍完整显示。

## 3. 安全渲染

`ProblemRenderer` 只负责生成带 JSON 数据占位符的 HTML 模板，不拼接可执行题面脚本：

1. `QJsonDocument` 序列化 Markdown 并转义 `<`，避免 `</script>` 注入。
2. WebView2 加载本地模板和本地 KaTeX/Markdown 资源；资源通过虚拟主机 `kide.local` 映射到 `assets/web`。
3. `marked` 生成 HTML，`DOMPurify` 移除 script/iframe/form/事件属性等。
4. `renderMathInElement` 处理 `$...$`、`$$...$$`、`\(...\)`、`\[...\]`；忽略 `pre`/`code`，所以代码块和转义美元符号不会被误当作公式。
5. 题面链接使用 `<base href="https://www.luogu.com.cn/">`；相对图片解析到洛谷。JS 再检查图片协议，只允许 http/https，移除 `file://`、`javascript:`、data 等。
6. 图片失败替换为 `[图片加载失败]`；CSS 限制最大宽度并保持比例。

KaTeX、marked、DOMPurify 均为本地静态资源，随部署目录复制，不依赖 CDN。许可证文件位于 `assets/web/*/LICENSE*`。

## 4. WebView2 原生子窗口

`WebView2Item` 是 `QQuickItem`，内部创建：

```text
QQuickWindow HWND
  └── STATIC child HWND
        └── WebView2 controller/webview
```

- 只在第一次设置 URL/HTML 时初始化，隐藏页面不会在启动时创建 Edge 进程。
- 通过 `mapToScene()` 和 devicePixelRatio 同步子窗口与 QML item 的几何。
- `visibleChanged`/最小化会隐藏原生窗口，避免拦截编辑器点击。
- 暴露 `url`、`html`、`currentUrl`、`title`、`loading`、`lastError`、`available`。
- `restrictToLuogu` 在 `NavigationStarting` 中拒绝非 HTTPS/非洛谷主机，用于登录 profile。
- `runJavaScript` 用 JSON 序列化传入代码，读取 `ExecuteScript` JSON 结果。
- `clearCookies` 通过 `ICoreWebView2CookieManager` 清理登录 profile。
- 已有安装继续使用兼容路径 `%APPDATA%/ContestIDE/ContestIDE/webview2/<name>`，以保留洛谷 Cookie 登录会话；全新安装使用 `%APPDATA%/KIDE/KIDE/webview2/<name>`。开发版低权限时回退到应用目录。

## 5. 登录与提交页面

登录和提交共用 `LuoguBrowserDialog` 中的一个 `profileName: "luogu"` WebView2：

- 登录：加载真实 `https://www.luogu.com.cn/auth/login`；账号、密码、验证码都由官方页面处理。
- 登录确认：在页面加载完成后执行 DOM 探测；如果仍能看到官方登录入口，返回未登录；否则遍历所有 `/user/<数字>` 链接，排除“个人中心”等菜单标签，优先 `lg-fg-*`/`target=_blank` 用户名。只有找到用户名才 `OJ.confirmLogin()`，否则显示“登录状态未确认”。真实登录中修复了“第一个 `/user/` 是 `/user/notification` 导致误报”的 bug。
- 提交：保存 `problemId/sourceCode` 快照，打开官方题目页；官方编辑器是“提交答案”tab 后的 CodeMirror 6。`填入代码` 自动打开 tab、选择 C++17、向 `.cm-content` 写入，并在页面内校验有效行和语言。
- 找不到编辑器、语言无法确认或内容不一致时，将快照复制到剪贴板，用户在官方页面粘贴、选择语言、完成验证并手动点击官方提交。
- 不自动点击最终提交按钮，不破解验证码，不伪造提交。
- 进入 `/record/<id>` 后，解析记录号/状态/得分/时间/内存/语言/代码长度/测试点；解析失败显示 `—`，官方页面仍保留。
- 关闭登录窗口但未确认登录时回到 Guest；用户可继续读题/本地评测。
- 真实记录 `R308603491` 已验证：Accepted、100、41 ms、788.00 KB、C++17 O2、10 个 AC；原生结果栏显示一致，且只提交一次。

## 6. 已知边界

- 未使用 Qt WebEngine：官方 Qt 6.8.3 Windows WebEngine 不支持 MinGW，本机无 MSVC；Qt WebView backend 也缺少插件。WebView2 是实际可运行的替代。
- 已用真实账号完成 P1001 自动提交并取得 Accepted（R308614599）；洛谷要求图片验证码，验证页在 IDE 内显示，用户完成后才提交，属于 B 类而非完全自动 A 类。
- 原生 WebView2 子窗口不能靠 QML z-order 控制；验证页显示时调用 `raiseToTop()`，否则会被题目 WebView2 覆盖。记录出现后正常流程应隐藏网页并只保留原生卡片。
- 图片验证码不再显示网页：`LuoguCaptchaDialog` 是独立顶层 Qt Quick Window，`CaptchaImageProvider` 提供图片；网页只负责读取 `.swal2-popup` 的图片和回填官方表单。没有 OCR 或验证码破解。
- DOM 自动填充依赖洛谷当前的提交 tab、CodeMirror 6 和语言下拉结构，页面改版后可能失效；失败时保留人工复制粘贴降级。
- 原生结果字段解析依赖当前 `/record/<id>` 页面文本；无法确认时显示 `—`，不做“最新记录”猜测。
- 会话过期、退出重登、429/Cloudflare/验证码异常尚未做完整真实回归。
- 题面缓存只在当前进程内存中，重启后重新联网；没有持久化离线题面缓存。
- KaTeX 不支持或写错的公式会显示可读错误而不是静默丢弃。
- 未实现 MLE/内存限制测量、自定义样例、批量提交、轮询压缩。
