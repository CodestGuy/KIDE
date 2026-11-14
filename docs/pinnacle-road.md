# 巅峰之路（Pinnacle Road）

## 范围

巅峰之路是 KIDE 账号菜单中的独立学习页面，以中心辐射式知识图谱展示题单树。
第一版使用 CSP-J 七个节点和 P1001–P1007，不包含其他知识点。

本分支没有修改 K 星发放、洛谷提交、AC 动画、K 星收藏、登录、WebView2 或
Problem Sheet 的原有实现。

## 完成度数据来源

题单完成度只使用：

```text
KIDE 服务端 user_solved_problems
```

这些行由 KIDE 内真实 AC 记录写入。洛谷同步得到的历史练习记录不在这个表中，
因此不会被静默计入题单。

客户端通过 `KideAccount.solvedProblems` 的账号作用域内存仓库读取这些记录，
再以 `(oj, problem_id)` 的规范键传给 `TopicGraphModel`。账号切换或退出时，
该仓库清空并重新同步，图谱不会继承上一账号的进度。

## 数据结构

标准格式：

```json
{
  "schemaVersion": 1,
  "treeVersion": 3,
  "contentHash": "…",
  "updatedAt": "2026-11-14T00:00:00Z",
  "tree": {
    "id": "csp-j",
    "name": "CSP-J",
    "root": {
      "id": "csp-j",
      "name": "CSP-J",
      "sortOrder": 0,
      "description": "",
      "metadata": {},
      "problems": [
        {"oj": "luogu", "problemId": "P1001", "sortOrder": 0}
      ],
      "children": []
    }
  }
}
```

节点使用稳定 ID、嵌套 `children`、题目 `(oj, problemId)`。解析后派生
`parentId` 并验证唯一 ID、父子关系、重复题目和最大层级。未来 OJ 通过
`(oj, problemId)` 和 `OJManager::openProblem(oj, problemId)` 扩展，不需要在
图谱组件中写平台分支。

## 解锁与完成规则

`TopicTree::computeProgress` 递归计算：

```text
叶子节点：unlocked = true
非叶子：unlocked = all direct children.complete
complete = unlocked && ownDone == ownTotal && all children.complete
```

状态：

| state | 含义 |
|---|---|
| `locked` | 子节点尚未全部完成 |
| `available` | 已解锁，自身尚未开始 |
| `in_progress` | 自身已有完成题目，但未全部完成 |
| `completed` | 自身及全部子节点完成 |

颜色：

```text
未完成 / 未解锁  #929BAA
正在完成         #FFD34D
已完成           #35D47D
```

只有 `unlocked == true` 的节点返回自身题目。根节点 CSP-J 在六个主领域完成前
不显示 P1001。

## 客户端分层

| 文件 | 职责 |
|---|---|
| `src/topics/TopicTree.h/.cpp` | JSON 解析、校验、父子和递归进度 |
| `src/topics/TopicGraphModel.h/.cpp` | 可见节点、状态、布局、边、面板数据 |
| `src/topics/TopicSheetService.h/.cpp` | 版本检查、服务器同步、缓存、草稿回退 |
| `qml/components/pinnacle/PinnacleRoadPage.qml` | 图谱、悬停、浮动、题目面板 |
| `src/oj/OJManager.*` | 平台中立 `openProblem(oj, problemId)` |
| `qml/components/ProblemSheet.qml` | `openProblem` 接入既有题面流程 |

服务端：

| 文件 | 职责 |
|---|---|
| `server/internal/topics/model.go` | 服务端树校验、规范 JSON、SHA-256 |
| `server/internal/store/topics.go` | 题单读取、原子替换、用户完成键 |
| `server/internal/httpapi/topics.go` | manifest/tree/admin HTTP |
| `server/internal/store/migrations/006_add_topic_sheets.sql` | 表结构与 CSP-J seed |

`src/topics/TopicSheetService` 是 QML 后端单例 `TopicSheets`，在登录成功后静默
检查版本；QML 不直接进行服务器请求或递归业务计算。

## 服务器 API

所有业务请求需要现有 KIDE Bearer session：

```http
GET /v1/topic-sheets/csp-j/manifest
GET /v1/topic-sheets/csp-j
PUT /v1/admin/topic-sheets/csp-j
```

Manifest：

```json
{
  "id": "csp-j",
  "name": "CSP-J",
  "scope": "system",
  "schemaVersion": 1,
  "treeVersion": 1,
  "contentHash": "bootstrap-csp-j-v1",
  "updatedAt": "2026-11-14T00:00:00Z"
}
```

Tree 返回同一 envelope，加 `tree` 和当前用户的 `solved` 键列表。
`ETag` 为 `"<contentHash>-<treeVersion>"`，支持 `If-None-Match`。

管理接口使用完整树原子替换：

```json
{
  "name": "CSP-J",
  "tree": {
    "id": "csp-j",
    "name": "CSP-J",
    "root": { "...": "..." }
  }
}
```

这一接口覆盖新增/删除节点、改名、排序、移动父子关系、增删/重排题目。
删除节点采用**整棵系统树替换**的显式规则：只替换 `topic_nodes` 和
`topic_problems`，不会删除 `user_solved_problems` 或其他用户数据。

管理权限由环境变量控制：

```text
KIDE_ADMIN_USER_IDS=<user-uuid>,<user-uuid>
```

未配置时管理接口全部返回 403。普通客户端无法修改系统题单。

## 同步、缓存与回退

缓存目录：

```text
QStandardPaths::AppLocalDataLocation/topic-sheets/system-csp-j.json
```

写入使用 `QSaveFile` 原子提交。缓存只写题单树，不写密码、Token 或账号进度。

流程：

```text
ensureLoaded()
  → 有效缓存
  → 否则内置草稿 assets/topics/csp-j.json

登录成功
  → GET manifest
  → treeVersion + contentHash 与缓存一致：不下载完整树
  → 不一致：GET tree → 校验 → 原子写缓存
  → 网络/校验失败：保留有效缓存；无缓存时使用内置草稿
```

`m_generation` 使旧请求不能覆盖新请求；`m_syncInFlight` 避免重复同步。
题单树是公共内容，用户进度始终由当前账号的 solved 仓库提供，不写入公共缓存。

内置草稿是允许的第一版本地 Draft Provider；它不冒充服务器成功，页面状态
来源会标记为 `draft`。

## 页面交互

- 入口：账号菜单“巅峰之路”，位于“我的 K星”上方。
- 根节点居中，一级节点围绕；初始不显示更深层。
- 悬停节点展开直接子节点；鼠标移动到子节点不会因父节点离开而立即收起。
- 500ms 延迟收起；进入子节点或题目面板取消收起。
- 节点有确定性小幅度漂浮，每节点相位/周期不同；边 Canvas 每帧读取节点实际位置。
- 节点悬停放大、发光增强、边高亮、标签变亮。
- 面板根据节点位置选择附近区域，并限制在客户区内；右侧节点使用右上安静区域，
  避免遮住展开的子节点。
- 面板显示状态、自身进度、锁定提示或题目行。
- 点击题目发出 `problemActivated(oj, problemId)`；Main 关闭页面并调用
  `ProblemSheet.openProblem` → `OJManager.openProblem` → 既有拉取/渲染流程。
- 关闭按钮返回原 IDE；`ProblemSheet` 的 WebView2 在页面期间暂停。

## 测试 Fixture

```text
--pinnacle-fixture
```

加载 `assets/topics/csp-j-debug.json`，其中包含仅用于测试的
动态规划 → 背包 DP → 01 背包层级，以及图论绿色、动态规划黄色、
其余灰色的 `fixtureState`。

Fixture：

- 不写服务器；
- 不写题单缓存；
- 不修改真实用户进度；
- Release 默认关闭，只有显式命令行参数启用。

```text
--pinnacle-draft       正常七节点草稿
--pinnacle-hover a,b   测试预览节点路径
--pinnacle-open-problem P1002  测试真实题面打开
--pinnacle-close-after 1800    测试返回 IDE
```

## 构建与测试

```text
Debug   CTest 24/24 passed
Release CTest 24/24 passed
Go      go test ./... passed
Go      go vet ./... passed
```

`tst_topicservice` 是可选的真实网络集成测试；未提供
`KIDE_TOPIC_TEST_BASE/CA/USER/PASSWORD` 时在 CTest 中 QSKIP。提供本地
PGlite API 和 HTTPS CA 后，登录、同步、版本一致缓存和写缓存实际通过。

C++ 新增 `tst_topicgraph`，覆盖：

- 树解析和重复节点拒绝；
- 叶子/非叶子解锁；
- 根节点 P1001 的锁定和六子节点全部完成后的解锁；
- 部分完成/全部完成；
- 可见节点和边；
- 多层展开与整体收起；
- 面板题目门禁；
- solved 列表被另一账号空列表替换时不残留旧完成状态。

缓存层实际验证：

- 向 `QStandardPaths::AppLocalDataLocation/topic-sheets/system-csp-j.json`
  写入标记为 `CSP-J CACHE` 的有效题单，页面实际加载该缓存并显示标记；
- 写入损坏 JSON 后重新启动，页面回退内置草稿且无崩溃；
- 删除缓存后重新启动，页面使用内置 CSP-J 草稿。

本机实际的 `AppLocalDataLocation` 为：

```text
C:\Users\ZK\AppData\LocalLow\KIDE\KIDE
```

这验证了缓存读取、缓存损坏回退和本地草稿回退。下载后写缓存的服务器
路径已通过本地 PGlite 测试 API 的 `tst_topicservice` 验证。

## 本地服务端集成验证（PGlite）

Windows PostgreSQL 二进制因缺少 `SeCreateGlobalPrivilege` 报 1314，无法启动；
改用 PGlite 0.5.16（PostgreSQL 18.6 WASM）加 `@electric-sql/pglite-socket`
在本机 `127.0.0.1:55433` 提供真实 PostgreSQL wire protocol。

实际验证：

- `kide-api` 启动时成功执行全部迁移，包括 `006_add_topic_sheets.sql`；
- manifest 返回 seed 版本 `treeVersion=1`、`contentHash=bootstrap-csp-j-v1`；
- tree 返回 7 个节点、6 个子节点和 P1001–P1007；
- 管理员 `PUT` 成功，版本变为 2，contentHash 变化，manifest 同步更新；
- 普通账号调用管理员接口返回 `403 admin_required`；
- 写入真实 `user_solved_problems` 后，tree 的 `solved` 返回 `luogu:P1002`；
- manifest 的 `If-None-Match` 返回 `304`（header 文件方式验证）；
- 通过本地 HTTPS 反向代理（自签名 CA）运行
  `tst_topicservice`：真实登录、manifest/tree 同步、版本一致时使用缓存，
  缓存文件落盘成功。

该验证使用临时 PGlite 数据目录和测试账号，不接触生产数据库。

## 生产部署

2026-11-14 已完成生产 API 部署：

```text
api.kide-dev.com.cn -> 39.109.110.152 (DogYun HK)
```

实际结果：

- `kide-api-1` 使用新镜像并 healthy；
- `kide-caddy-1`、`kide-db-1` 保持 running；
- `schema_migrations` 为 `1..6`，006 已应用；
- `topic_sheets` 存在 CSP-J seed，`tree_version=1`；
- `https://api.kide-dev.com.cn/healthz` 返回 200；
- 未认证 topic manifest 返回 401；
- 使用临时生产测试账号登录后，manifest/tree 返回 CSP-J 七节点；
- 使用测试账号实际打开账号菜单 → 巅峰之路，图论显示绿色 `1/1`；
- 第二个临时账号显示所有节点灰色，验证账号进度隔离；
- 两个临时账号已从生产删除，生产用户数恢复为 4。

### 生产管理员配置

生产 `.env` 已配置主账号 `Coding_Guy` 的管理员 UUID，并通过 `compose.yaml`
传入 API：

```text
KIDE_ADMIN_USER_IDS=<Coding_Guy UUID>
```

管理接口 `PUT /v1/admin/topic-sheets/csp-j` 已启用并使用现有 KIDE Bearer 会话
校验管理员身份。管理员 UUID 不写入仓库。

服务端新增 `internal/topics/model_test.go`，覆盖校验和确定性内容哈希。

## 实际 GUI 验证

![初始图谱](<D:\KIDE\docs\screenshots\pinnacle_initial.png>)

![悬停题目面板](<D:\KIDE\docs\screenshots\pinnacle_hover.png>)

![多层展开](<D:\KIDE\docs\screenshots\pinnacle_multilevel.png>)

![真实打开 P1002](<D:\KIDE\docs\screenshots\pinnacle_problem.png>)

![根节点锁定](<D:\KIDE\docs\screenshots\pinnacle_root_locked.png>)

![关闭后恢复 IDE](<D:\KIDE\docs\screenshots\pinnacle_return.png>)

实际 Win32 鼠标验证：

- 将鼠标移动到图论节点，题目面板出现；
- 从动态规划移动到背包 DP，DP 的子节点没有因离开父节点而消失；
- 点击图论面板中的 P1002 行，页面退出并通过现有 Problem Sheet 打开真实
  洛谷 P1002 题面；
- 关闭测试后恢复 IDE。

![1280×720 窗口（125% DPI 物理截图）](<D:\KIDE\docs\screenshots\pinnacle_1280.png>)

150% DPI：

![150% DPI](<D:\KIDE\docs\screenshots\pinnacle_150.png>)

1600×900：

![1600×900](<D:\KIDE\docs\screenshots\pinnacle_1600.png>)

1920×1080（鼠标停留在动态规划，面板同时可见）：

![1920×1080](<D:\KIDE\docs\screenshots\pinnacle_1920.png>)

`pinnacle_1280.png` 是在 125% DPI 下将窗口恢复到 1280×720 逻辑尺寸后的实际
渲染结果；节点、标签和根节点均保持完整，没有裁剪或重叠。
`pinnacle_150.png` 是 150% DPI 下的实际渲染结果，文字、六边形节点和底部
标签均完整。1600×900 和 1920×1080 也完成了实际窗口截图。

实际 P1002 题面通过现有 Problem Sheet 和洛谷题面加载流程打开，并使用现有
WebView2 渲染器显示。

生产真实账号菜单：

![账号菜单](<D:\KIDE\docs\screenshots\pinnacle_account_menu.png>)

生产测试账号 A（P1002 完成）：

![生产账号 A](<D:\KIDE\docs\screenshots\pinnacle_production.png>)

生产测试账号 B（无完成记录）：

![生产账号 B](<D:\KIDE\docs\screenshots\pinnacle_production_other.png>)

## 已知限制

1. 生产 API 和迁移 006 已部署并验证；管理员已配置为主账号 `Coding_Guy`。
2. 真实账号验证使用了两个临时生产测试账号，验证后已删除；生产现有 4 个用户。
   用户自己的日常账号没有在本次会话中登录验证。
3. 生产 PostgreSQL 迁移、API、客户端真实登录/同步/缓存和两个账号的进度隔离
   均已实际验证。
4. 未在真实洛谷账号的完整 AC 后由本会话重新提交一道题验证进度变化；临时账号的
   solved 记录通过生产 `user_solved_problems` 注入并验证，随后随账号删除。
5. 已通过 Win32 将窗口恢复到 1280×720、1600×900、1920×1080 并截图；
   150% DPI 也完成实际渲染验证。所有截图均无文字裁剪或节点重叠。

## 交付状态

```text
main:    5139e91 + 本次交付文档提交
Release: E736E10E0CBB891508B29DF3A749BEC743482D6553DD4322A96847E56BD1F110
API:     https://api.kide-dev.com.cn (healthy)
Schema:  1..6
```
