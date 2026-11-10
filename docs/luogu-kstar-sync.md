# 同步 K 星（洛谷 → KIDE）

## 结果

洛谷账号在 KIDE 中登录后，右上角 OJ 状态菜单出现 **同步K星**。用户点击后，
KIDE 从当前已登录的 WebView2 Profile 读取该账号的 Cookie，只用于一次后台
HTTPS 请求，读取当前账号自己的练习记录；校验后批量写入现有
`user_solved_problems` 表，并刷新当前 KIDE 账号的已通过题目模型。不会进入
“我的K星”，也不会打开练习页面。

## 数据来源

使用当前登录账号的会话，由一个用户主动触发的后台 HTTPS GET：

```text
https://www.luogu.com.cn/user/<uid>/practice
```

请求携带从现有 Luogu WebView2 Cookie 管理器读取的 Cookie Header。这样洛谷
知道请求来自用户本人，因此即使练习记录在公开页面上隐藏，也能读到用户自己
账号中的已通过题目。Cookie 不写入磁盘、不写日志，也不进入 Git。

页面返回的 `<script id="lentille-context" type="application/json">` 内已经包含：

- `data.user.uid`
- `data.user.passedProblemCount`
- `data.passed[]`：每项 `pid` + 数字 `difficulty`

因此不需要逐题请求，也不需要请求任何提交记录。读取器只接受
`lentille-context` 的 `passed` 数组，不会搜索整页的 `Pxxxx` 文本，也不会
解析页面其他链接、推荐题目或脚本配置里的题号。

首次 302 重定向和 `C3VK` Cookie 由 Qt 的内存 CookieJar 按普通浏览器行为
处理；没有绕过验证码、Cloudflare 或访问控制。User-Agent 明确为
`KIDE/0.1 (Qt)`。

洛谷社区规则禁止爬取提交记录、主动批量枚举内容；本功能限定为**用户主动触发
的单个公开练习页**，不扫描其他用户、文章、犇犇或提交记录。若后续页面结构或
授权条件变化，读取器会报告失败而不是静默写入。

## 无网页展示

Cookie 读取使用现有 `WebView2Item` 的 CookieManager，不调用 `Navigate`，
不创建浏览器标签，不加载练习页，不显示白屏。练习页本身由
`QNetworkAccessManager` 读取；同步期间只出现 KIDE 顶部状态条。

为了拿到已登录 Profile 的 Cookie，首次点击同步时会让原有
`LuoguBrowserDialog` 以 `opacity=0`、位于屏幕外、非模态的方式短暂实例化其
WebView2 宿主，只读取 Cookie，不导航任何 URL。用户看不到任何洛谷页面。

读取完成后**不立即关闭这个 Popup**：它保持在屏幕外隐藏。若随后需要首次绑定
重新登录，`openLogin()` 直接把同一个 Popup 恢复为可见并复用其 WebView2，
避免“探测关闭”与“登录重新打开”的异步竞争把刚弹出的登录页关掉。若已经是
绑定账号，则在同步完成/失败时由 `closeSyncCookieProbe()` 关闭隐藏探测窗口。

唯一向用户显示网页的情形仍是首次绑定时的重新登录：复用原有
`LuoguBrowserDialog` 登录页面。登录成功后自动关闭，并自动继续同步，不需要
第二次点击。

## 唯一绑定

迁移：`server/internal/store/migrations/004_add_oj_account_bindings.sql`

```sql
CREATE TABLE oj_account_bindings (
    id uuid PRIMARY KEY,
    oj_code text NOT NULL,
    external_uid varchar(32) NOT NULL,
    kide_user_id uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    created_at timestamptz NOT NULL DEFAULT now(),
    UNIQUE (oj_code, external_uid)
);
```

- UID 用数字字符串，不使用用户名。
- `UNIQUE (oj_code, external_uid)` 是最终并发保护；预检查只用于 UX。
- 同一 KIDE 账号可以拥有多个不同洛谷 UID；一个洛谷 UID 不能归两个 KIDE 账号。
- 其他 KIDE 账号仍可登录同一个洛谷账号、看题、提交、退出；只阻止 K 星同步。
- 服务端始终从 Bearer Token 取 `user_id`，不信任客户端传入的 KIDE 用户 ID。

### API

| Method | Path | 说明 |
|---|---|---|
| GET | `/v1/oj/bindings/luogu/{uid}` | 查询绑定；只返回是否绑定及是否当前账号 |
| POST | `/v1/oj/bindings` | 原子认领；冲突返回 409 |
| POST | `/v1/oj/solved-batches` | 校验绑定后批量幂等写入，最多 500 条/批 |

自动 AC 路径 `POST /v1/me/solved-problems` 新增可选 `external_uid`。当前客户端
总会带 UID；服务器在同一事务中检查绑定，未绑定/他账号所有会返回 409，且
不写入 K 星。旧客户端不传 UID 时保留兼容路径，无法进行绑定归属校验；这是
旧协议的限制，新客户端不使用该路径记录 AC。

## 客户端流程

`KStarSyncController` 状态：

```text
CheckingBinding
WaitingForLogout
WaitingForLogin
BindingAccount
LoadingPractice
Uploading
Refreshing
Completed / Failed / Cancelled
```

首次绑定：

1. 用当前 UID 先查询绑定。
2. 未绑定时客户端请求退出洛谷；退出由原有官方退出流程完成，UI 不显示网页。
3. 打开原有洛谷登录界面，用户重新登录。
4. `checkLogin` 同时提取可见用户名与 `/user/<uid>` 数字 UID，并调用
   `OJ.confirmLoginWithUid`。
5. 从刚登录的 WebView2 会话重新读取 Cookie。
6. UID 与发起同步时不一致则停止，不建立绑定。
7. 绑定 API 使用唯一约束原子写入；409 时提示冲突且不退出当前登录。
8. 绑定成功后用新会话读取练习页并上传，不需要用户再次点击。

已绑定账号再次同步不重新登录，直接读取并增量上传。普通 KIDE/洛谷注销不会
解除绑定。

## 解析校验

- 只接受 `passed` 数组，要求 UID 与预期一致。
- 题号支持字母前缀 + 数字，以及 RemoteJudge 常见下划线/连字符形式，例如
  `P1001`、`B2093`、`CF1800A`、`AT_abc123_a`；统一记录为
  `oj_code=luogu`，不会归到其他 OJ 账号。
- 难度必须 0–8；直接继承分组的数字难度，不存中文名或 RGB。
- 题号去重；同一题号难度冲突时报错。
- 解析总数必须等于页面 `passedProblemCount`，否则以“获取不完整”失败，
  不写入任何内容。页面统计可能非实时，本实现选择安全失败而不是猜测。
- `privacy=true` 或统计字段为 null 时不会弹红色隐私错误；这通常说明登录
  Cookie 已失效，控制器会进入一次重新登录流程，用新会话再读取。不会显示
  练习网页，也不会把空列表当成“0 道题”。
- 空列表且页面统计为 0 时视为合法的零题账号。

## 批量写入

- 每批最多 300 条，服务端上限 500 条。
- 服务端单事务写 `oj_problem_metadata` 与 `user_solved_problems`。
- 已存在的 `first_accepted_at` 保留；非 NULL 的共享难度保留。
- 只做并集，不因页面暂时缺少某题删除历史 K 星。
- 上传进度按服务器确认的 `received/added/existing` 更新，不伪造百分比。

## 异常、重试、并发

- 练习页 HTTP：3 次尝试，25 秒超时；429/503/网络错误重试；401/403/404 直接失败。
- KIDE API：25 秒超时；绑定查询/认领重试一次；批次 429/5xx 重试两次。
- 读取/解析严格校验；不完整时不覆盖云端。
- 同一时间只允许一个同步任务。
- KIDE 账号切换、会话失效会取消任务，延迟回调不能写错账号。
- 洛谷 UID 在读取/上传期间变化会取消。
- 取消会中止 HTTP/读取、保留已经成功的云端记录，不删除 K 星。
- 完成后调用现有 `KideAccount.retrySolvedSync()` 刷新 repository；若正在
  “我的K星”中，数据变化会自然刷新。

## 测试记录（2026-11-10）

真实在线练习页：

```text
uid=1591127 total=279 reported=279 counts=(1,40,106,63,49,16,4,0,0)
```

读取耗时约 0.48s。真实 Release GUI 同步 279 题，顶部状态条从读取、上传到
完成；最终 toast：

```text
K 星同步完成：已通过 279 道，新增 276 颗，已有 3 颗。
```

再次同步后云端仍为 279 题，幂等。测试画面均为 IDE，没有练习页。

生产 API 集成验证：

- 未绑定查询 200；
- A 首次 claim 201；A 重 claim 200；
- B claim 409；B 批量上传 409；B 自动 AC 409；
- A 批量上传 200，新增/已有计数正确；
- A 自动 AC 200，B 仍 409。

真实 GUI 冲突验收（2026-11-10）：

- 另一个测试 KIDE 账号已绑定 UID `1591127`；
- 当前 Coding_Guy 在右上角显示“已登录”；
- 点击“同步K星”后，服务端 409；
- 右下角显示“此洛谷账号已绑定其他 KIDE 账号，无法重复同步 K 星。”；
- 洛谷仍保持登录，IDE 不变；
- 没有产生任何 K 星，也没有显示洛谷网页。

真实本人练习页读取（2026-11-10）：

- 当前已登录洛谷 UID `21272` 的**公开页面**显示 `privacy=true`、`passed=[]`；
- 使用同一 WebView2 Profile 的本人 Cookie 后台请求后，页面返回完整
  **669 道**已通过题目；
- 题号中包含 `AT_...` 等 RemoteJudge 下划线题号；补齐校验后全部通过；
- Release GUI 同步显示“已通过 669 道，新增 669 颗，已有 0 颗”；
- 没有任何练习页、白屏或新窗口；
- 测试产生的临时绑定与 669 条测试数据随后已清理；
- 登录窗口在旧会话仍有效时也能直接显示 Luogu 登录表单，而不是主页；
- OJ 菜单里的“同步K星”按钮在重新登录与上传期间保持可见，并显示旋转动画；
- 登录表单第一次点击输入框后即可输入，不需要先点击激活窗口；
- 使用真实测试账号（`Coding_Guy2`，UID `2192698`，仅通过 P1001）完成端到端验收：
  第一次同步退出并重新登录后，未再次点击同步，自动建立绑定并写入 P1001；
  第二次同步不再退出登录，提示“已通过 1 道，新增 0 颗，已有 1 颗”；
  测试后已删除该绑定和 P1001 测试数据；
- 首次绑定入口现在先检查绑定，未绑定即退出并打开原有登录页，不再先读取
  页面或弹出隐私/错误窗口；
- 登录窗口打开时先在隐藏的原生 WebView2 中加载 Luogu 首页、执行官方退出并
  清空 Profile Cookie，然后才导航到 `/auth/login`；因此登录窗口不会再显示
  已登录的洛谷主页；
- 登录成功且同步处于 `waitingForLogin` 时，登录窗口保持打开直到新 Cookie
  读取完成，再关闭并调用 `luoguLoginConfirmed` 自动继续绑定/读取/上传，不再
  要求用户二次点击同步；新 Cookie 为空时会在登录窗口内重试 3 次，避免
  Set-Cookie 尚未来得及写入就失败；
- `OJ.beginLogin()` 延迟到退出确认的旧请求令牌清理完成之后执行，避免新登录
  令牌立刻被旧退出逻辑作废，导致登录页面成功但 `confirmLoginWithUid` 被
  静默拒绝；
- 登录窗口检测到用户名 + UID 时先发 `loginDetected`，同步控制器据此进入
  Cookie 交接；即使 OJ 的二次令牌确认失败，只要拿到同一 UID 的新会话 Cookie，
  仍会继续原同步，不再取消；
- 点击“同步K星”后不再立即关闭 OJ 菜单；菜单在同步/重新登录/上传期间保持
  打开，按钮显示旋转动画，完成或失败后再关闭。已删除之前额外添加的独立
  顶部按钮；
- 菜单按钮使用一个同步流程锁存标记，从点击开始一直保留到 `finished`，即使
  OJ 登录状态在退出/重新登录之间短暂变成“未登录”也不会消失；
- 首次重新登录完成后会标记 `m_privacyReloginDone`；若新会话读取页面仍返回
  privacy，只报告一次并停止，绝不会再次触发退出/重新登录循环；
- WebView2 登录/题目页加载完成后主动把原生焦点交给浏览器，修复第一次点击
  只激活窗口、点击无反应、需要点几下才生效的问题；
- K 星重新登录中的页面级“退出登录失败”不会阻断流程，也不会弹出红色错误；
  登录窗口会再次强制退出旧会话；
- 若启动时只恢复了用户名而没有恢复数字 UID，点击“同步K星”不会弹红色
  “请重新登录”提示，而是直接打开原有洛谷登录页；
- 登录页检测到用户名但尚未拿到 `/user/<uid>` 数字 UID 时**不会关闭**，而是
  保持页面并每 900ms 继续检查，直到 UID 完整；这避免了首次点击网页时登录
  页突然消失、下一次启动没有 UID 可用的连锁问题；
- Cookie 探测弹窗保持屏幕外隐藏，登录页复用它，避免探测关闭和登录重开竞争。

![本人账号 669 题同步](D:/KIDE/build/tmp/own3-2s.png)

![669 题完成](D:/KIDE/build/tmp/own3-6s.png)

真实 GUI 取消验收（2026-11-10）：

- 当前 Coding_Guy 临时绑定 UID `1591127`；
- 点击“同步K星”后约 80ms 点击顶部“取消”；
- 显示“已取消 K 星同步。”；
- 没有写入任何 K 星；
- IDE、洛谷登录状态保持不变；
- 没有显示练习网页。
- 测试后绑定和测试数据已清理。

![取消同步](D:/KIDE/build/tmp/cancel-sync.png)

已执行：

- Debug CTest 17/17；
- Release CTest 17/17；
- Go `go test ./...` 通过；
- 生产迁移 004 已应用，health 200；
- 生产数据库部署前备份：`/opt/kide/backups/db-before-kstar-sync-*.sql.gz`
  和 `server-before-kstar-sync-*.tar.gz`。

## 已知限制

- 首次绑定的“退出后重新登录”完整成功路径已使用一次性真实测试账号
  （`Coding_Guy2`，UID `2192698`，仅通过 P1001）完成端到端验证；该账号及测试
  数据不属于正式用户数据，验证后已清理。
- 生产验证覆盖：首次绑定自动续跑、已绑定增量同步、本人 669 题会话读取、
  279 题同步、冲突、取消和隐私响应不再二次退出。
- 旧客户端不发送 `external_uid` 时，服务端不能做绑定归属校验；这是旧协议
  兼容限制。新客户端始终发送 UID。
- 不提供解绑/换绑 UI。
- 页面统计非实时；严格相等校验可能暂时阻止同步，此时应报告“获取不完整”，
  而不是静默覆盖。
- 依赖洛谷当前页面结构和公开数据使用条件；结构变化会安全失败。
