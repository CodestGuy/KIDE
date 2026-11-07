# 洛谷接入说明

## 1. 题面接口

已验证真实请求：

```text
https://www.luogu.com.cn/problem/P1001?_contentOnly=1   HTTP 200
https://www.luogu.com.cn/problem/B2007?_contentOnly=1   HTTP 200
https://www.luogu.com.cn/problem/P17810?_contentOnly=1  HTTP 200
```

返回仍是 HTML，题面数据在：

```html
<script id="lentille-context" type="application/json">…</script>
```

当前使用字段：

```text
data.problem.pid
data.problem.name
data.problem.content.background
data.problem.content.description
data.problem.content.formatI
data.problem.content.formatO
data.problem.content.hint
data.problem.samples
data.problem.limits.time
data.problem.limits.memory
```

### 本阶段修复的 Bug

旧实现只读取 `background`，忽略了独立的 `description`：

- B2007 `background` 为空、`description` 有 134 字符，旧实现因此只剩格式和提示；
- P1001 同时有 background 和 description，旧实现丢失了真正的题目描述；
- P17810 background 为空、description 978 字符，同样受影响。

现在 `ProblemData` 保存两个字段，`buildMarkdown()` 只在非空时输出对应章节，不合并、不重复。测试覆盖“有背景”和“无背景”两种结构。

## 2. 题号与 URL

接受 `P1001`、`p1001`、`P17810`、`B2007`、`b2007` 和官方 HTTPS 题面 URL。

拒绝：

- `ABC`、`12345`、`P`、`B`、`Pabc`；
- HTTP；
- 伪造域名（如 `www.luogu.com.cn.evil.test`）；
- 非 `www.luogu.com.cn`/`luogu.com.cn` 主机、端口、userinfo、额外路径。

重定向后再次验证最终 host。

## 3. 公式与图片渲染

使用本地 WebView2 页面：

```text
assets/web/problem.html
  ├── marked 4.3.0
  ├── DOMPurify 3.0.11
  └── KaTeX 0.16.11 + fonts
```

- `$a_i$`、`$1 \le n \le 10^5$`、`$$\sum...$$`、`\(...\)`、`\[...\]` 由 KaTeX auto-render 处理。
- `pre`/`code` 在 auto-render 的 ignoredTags 中，代码块中的 `$` 不会被当作公式。
- 题面 Markdown 先经 marked，再经 DOMPurify；题面中的脚本、iframe、表单和事件属性被移除。
- `<base href="https://www.luogu.com.cn/">` 用于相对图片/链接；图片协议必须是 http/https，禁止 `file://` 和 `javascript:`。
- 图片最大宽度限制为正文宽度，加载失败显示占位。
- 本地 KaTeX/Markdown 资源不依赖 CDN；许可证在 `assets/web/katex/LICENSE`、`assets/web/marked/LICENSE.md`、`assets/web/dompurify/LICENSE`。

已验证：

- P1001 背景、描述、输入/输出、提示；
- P1001 的 `\bm`、`\le` 公式排版；
- P1001 的公开广告图片在 WebView2 中实际加载；
- P17810 的长英文 description 和数学变量。

## 4. 为什么不是 Qt WebEngine

实际检查结果：

- 当前 Qt 6.8.3 套件是 `mingw_64`；
- 官方 Qt 6.8.3 Windows WebEngine 不支持 MinGW（Qt 官方 platform notes 明确写明）；
- 本机没有 MSVC；按用户态 winget 尝试安装 VS Build Tools 失败（找不到适用的安装程序，安装器需要管理员/完整安装）；
- Qt 在线仓库当前没有可安装的 MinGW `qtwebengine` 包；
- 已安装的 Qt WebView 二进制缺少 Windows backend，实测报 `No WebView plug-in found!`。

因此不能诚实地说“已安装 Qt WebEngine”。本构建改用 Windows 官方 WebView2（Edge 内核）作为真实内嵌浏览器，保留官方页面/JS/Cookie 能力，但不是 Qt WebEngine。

## 5. 登录

- 登录页：`https://www.luogu.com.cn/auth/login`，在 IDE 内 WebView2 中显示。
- 用户直接在官方页面输入账号、密码、验证码；IDE 不绘制仿冒表单，不读取/保存密码。
- 独立 profile `luogu`，与题面 profile `problem` 隔离。
- 只允许 HTTPS 洛谷域名导航；第三方 OAuth 页面会被拦截，账号/密码登录不受影响。
- 登录状态检测：
  - 若页面仍显示官方登录入口，判定未登录；
  - 否则遍历所有 `a[href]`，只接受可见、文本非空且 href 匹配 `^/user/[0-9]+$` 的链接；
  - 排除“个人中心/用户设置/练习情况”等菜单标签，优先带 `lg-fg-*` 类名或 `target=_blank` 的用户名链接；
  - 只有找到用户名才调用 `confirmLogin()`；无法确认时显示“登录状态未确认”，绝不凭空设置 LoggedIn。
  - 真实测试中发现：第一个 `/user/` 链接是 `/user/notification`（无文本），旧探测会漏掉已登录状态；已修复并重启验证。
- Cookie 由 WebView2 持久化 profile 管理；IDE 不打印 Cookie 值。
- 退出登录通过 CookieManager 清除全部 Cookie，并回到 Guest。

## 6. 提交与结果

- 提交前检查登录、题号、源码非空；创建 `problemId/sourceCode` 快照。
- 打开官方题目页；官方提交编辑器是 CodeMirror 6，位于“提交答案”tab 后；`填入代码` 会打开该 tab、选择 C++17、写入 `.cm-content` 并校验页面代码/语言。
- 自动填入失败时复制代码，用户手动粘贴、选择语言、完成官方验证并点击提交。
- 不自动点击最终提交，不绕过验证码/Cloudflare，不重复提交。
- 进入官方 `/record/<id>` 页面后，从 URL 取记录号；从页面文本提取状态/分数/时间/内存/语言/代码长度/测试点。无法可靠识别时显示 `—`，保留官方页面。
- 真实自动提交测试已完成一次 P1001：
  - 原生按钮发起，后台填入并触发官方提交；洛谷要求图片验证码，用户在 IDE 内官方验证窗口完成；
  - 记录 `R308614599`，官方链接 `https://www.luogu.com.cn/record/308614599`；
  - 状态 Accepted、100 分、C++17 O2、40 ms、836.00 KB、10 个测试点全 AC、136 B；
  - 未重复提交；属于 B 类“自动提交成功但需要官方验证”。
- 此前的 `R308603491` 仍是已完成的真实 Accepted 记录（41 ms / 788.00 KB）。
- 图片验证码使用独立原生窗口：网页侧只在 `.swal2-popup` 内读取真实验证码 `img`，canvas/data URL 或同源 XHR 取得图片字节，交给 `CaptchaImageProvider`；用户输入后回填官方 input，点击官方 `.swal2-confirm`，根据弹窗错误/关闭/记录 URL 判断结果。真实验证码本次未重新触发，不能声称已完成真实验证码 E2E。

## 7. 错误与安全

- 403：显示访问受限，不绕过。
- 429：提示频率限制。
- 其他 HTTP：显示真实状态码。
- 网络错误/超时：20 秒超时并显示错误。
- 页面无 `lentille-context`：检测 Cloudflare challenge 并明确未绕过；否则提示页面结构变化。
- 题面 WebView2 profile 不含登录 Cookie；题面 JS 只运行本地可信渲染资源，题面 HTML 经 DOMPurify。
- 不把密码写入源码、QML、CMake、配置、脚本、命令行或日志。
