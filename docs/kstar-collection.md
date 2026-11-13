# K 星永久收藏系统

## 1. 业务规则

一颗 K 星只在以下事件发生时产生：

```text
KIDE 当前登录账号
  + 当前 KIDE 账号绑定的洛谷账号
  + 洛谷题目
  + 一次由 KIDE 真实自动提交产生的 Accepted 终态
```

服务器以：

```text
(user_id, oj_platform, problem_id)
```

为唯一键。洛谷历史过题表 `user_solved_problems` 与 K 星表
`kide_ac_awards` 完全独立；同步历史题目不会创建 K 星。

重复 AC 返回第一次的记录，不重新抽取皮肤、不修改时间。

## 2. 永久皮肤目录

权威目录：

```text
assets/kstars/catalog.json
```

目录版本：

```text
2026-11-14.1
```

当前目录：

```text
9 个普通纯色星
94 个特殊纸星
共 103 个槽位
```

九色顺序固定：

```text
gray, red, orange, yellow, green, cyan, blue, purple, black
```

ID 规则：

```text
kstar:plain:<color>
kstar:special:<color>:<six digit index>
```

例如：

```text
kstar:plain:red
kstar:special:red:000001
```

`kstar:special:*` 的序号来自正式素材文件名一次性的稳定编号。已发布 ID 永远不能
复用或改指向另一张图片。新增素材必须分配新编号并重新生成 catalog。

生成命令：

```powershell
& D:\ana\python.exe tools\kstars\build_catalog.py
```

该脚本：

1. 读取 `assets/paperstars/manifest.json`；
2. 为 9 个颜色生成普通星槽位；
3. 为 94 个特殊星分配稳定 ID；
4. 生成 256×256 缩略图；
5. 写入客户端 `assets/kstars/catalog.json`；
6. 写入服务器 `server/internal/kstars/catalog.json`。

服务器只接受自己嵌入的官方目录；客户端提交的 `catalog_version` 只作诊断，不用于
选择皮肤。

## 3. 服务器数据库

迁移：

```text
server/internal/store/migrations/005_add_kide_ac_awards.sql
```

表：

```sql
CREATE TABLE kide_ac_awards (
    id uuid PRIMARY KEY,
    user_id uuid NOT NULL REFERENCES users(id) ON DELETE CASCADE,
    oj_platform text NOT NULL,
    problem_id varchar(64) NOT NULL,
    ac_record_id varchar(64),
    difficulty smallint NOT NULL,
    skin_id text NOT NULL,
    skin_catalog_version text NOT NULL,
    acquired_at timestamptz NOT NULL DEFAULT now(),
    UNIQUE (user_id, oj_platform, problem_id)
);
```

没有独立的收藏计数表。收藏数量由：

```sql
SELECT skin_id, COUNT(*)
FROM kide_ac_awards
WHERE user_id = $1
GROUP BY skin_id;
```

聚合得出。

### 原子性

[store/kstars.go](<D:\KIDE\server\internal\store\kstars.go>) 使用：

```sql
INSERT ... ON CONFLICT (user_id, oj_platform, problem_id) DO NOTHING
RETURNING ...
```

冲突时回读已存在记录。因此：

- 两个客户端同时提交同一道题，只有一条记录；
- 第二个客户端得到 `newlyAwarded = false`；
- 不重新抽皮肤；
- 不修改第一次获得时间。

### 绑定

首次 K 星领取会在同一事务中建立 OJ UID ↔ KIDE 账号绑定（如果尚未绑定）。
如果该洛谷 UID 已属于另一个 KIDE 账号，事务返回 409，不共享收藏。

## 4. 服务器 API

已部署到：

```text
https://api.kide-dev.com.cn
```

### 领取

```http
POST /v1/kstars/claim
Authorization: Bearer <KIDE token>
Content-Type: application/json
```

```json
{
  "oj": "luogu",
  "problem_id": "P1001",
  "record_id": "123456789",
  "difficulty": 1,
  "external_uid": "1591127",
  "catalog_version": "2026-11-14.1"
}
```

客户端不能提交 `user_id` 或 `skin_id`。服务器：

1. 从 Token 得到 `user_id`；
2. 校验 OJ、题号、Record ID、难度、UID；
3. 校验官方 Catalog；
4. 从难度得到颜色；
5. 按 80% 普通 / 20% 特殊规则选合法皮肤；
6. 唯一约束原子写入；
7. 返回实际入库的皮肤。

### 收藏

```http
GET /v1/kstars/collection
Authorization: Bearer <KIDE token>
```

返回：

```json
{
  "catalogVersion": "2026-11-14.1",
  "items": [
    { "skinId": "kstar:plain:red", "count": 2 }
  ]
}
```

### 获得流水

```http
GET /v1/kstars/awards
```

用于服务器审计/后续管理，不作为客户端图鉴的逐条下载来源。

## 5. 客户端

### 数据模型

[KStarCollectionModel](<D:\KIDE\src\kstars\KStarCollectionModel.h>)：

- 读取官方 Catalog；
- 建立 9 个颜色分类；
- 每个分类是独立 `QAbstractListModel`；
- 以 server collection 的 `skinId/count` 聚合结果填充；
- 不修改 Catalog 中任何皮肤的永久身份。

[KStarClient](<D:\KIDE\src\kstars\KStarClient.h>)：

- 使用现有 KIDE Token；
- 不读取 Cookie；
- 不保存 Token；
- 登录后预取收藏；
- 账号切换时清空上一账号的显示；
- 领取请求带有限重试与本地待确认事件队列（最多 32 条，不含敏感信息）。

### AC 奖励一致性

真实 AC 路径：

```text
AC 终态
  → 确认本次是自动提交、cloudRecordEligible、KIDE 已登录、洛谷 UID 存在
  → 开始白光
  → 请求服务器领取
  → 服务器返回皮肤 ID
  → 映射本地 Catalog
  → 再开始星星旋转/生长
```

预览记录或未登录 KIDE 的 AC 只播放原有视觉动画，绝不发送领取请求。

[AcLuckyStarOverlay](<D:\KIDE\qml\components\ac\AcLuckyStarOverlay.qml>) 新增
`startPending()` / `applyAwardSkin()`。白光立即开始，但在服务器确认前不宣布
新收藏；2.6s 超时使用纯色视觉回退。

特殊星资源缺失时，服务器仍保留真实 `skin_id`，客户端仅做视觉回退，不修改收藏。

### 图鉴

[KStarsOverlay.qml](<D:\KIDE\qml\components\kstars\KStarsOverlay.qml>):

- 场景只覆盖客户区，Windows 标题栏保持原生；
- 深色陈列馆背景；
- 九色纵向 `ListView`；
- 每类一条横向 `ListView`；
- 官方全量槽位，未获得显示暗色星形空槽；
- 已获得显示 256px 缩略图；
- `X2`、`X3` 只在数量 >1 时显示；
- 左上角红色 X，52px 命中区；
- Esc 同样关闭；
- 垂直滚轮始终滚动页面；
- Shift+滚轮 / 横向触控板滚动分类条；
- `reuseItems: true`；不启动长期粒子/漂浮动画。

视觉截图（图鉴数据为 `--kstars-fixture` 测试收藏，不是真实账号数据）：

![九色陈列馆上部](<D:\KIDE\docs\screenshots\kstars_gallery.png>)

![滚动到中部](<D:\KIDE\docs\screenshots\kstars_scroll_mid.png>)

![蓝色/紫色/黑色与空槽](<D:\KIDE\docs\screenshots\kstars_gallery_bottom.png>)

![横向滚动与悬停](<D:\KIDE\docs\screenshots\kstars_horizontal.png>)

![Esc 关闭后的测试登录页](<D:\KIDE\docs\screenshots\kstars_closed.png>)

旧 `KStarField` 光点组件已从 CMake、主入口和 QML 运行时移除；旧光点素材不再打包。

### “同步数据”

`OJAuthStatusButton.qml` 的菜单项和内部提示已从“同步K星”改为“同步数据”。

它仍只同步洛谷历史过题到 `user_solved_problems`：

- 不写 `kide_ac_awards`；
- 不增加收藏；
- 不重抽皮肤；
- 不影响首次 KIDE AC 奖励。

## 6. 真实部署与验证

### 部署

服务器：

```text
39.109.110.152
/opt/kide/deploy
```

旧源码备份：

```text
/opt/kide/server.pre-kstars-20261113T163459Z
```

生产数据库备份（部署前）：

```text
/opt/kide/backups/kide-20261113T163412Z.dump
```

迁移后：

```text
users = 4
schema_migrations = 1..5
kide_ac_awards = 0（清理测试账号后）
```

公开服务：

```text
GET https://api.kide-dev.com.cn/healthz
{"status":"ok"}
```

### 已实际执行的服务器测试

使用生产 API、测试 KIDE 账号、测试 UID，结束后删除账号：

```text
first request                  newlyAwarded=true
same problem duplicate         newlyAwarded=false
other KIDE account same problem newlyAwarded=true
two simultaneous claims        true=1 false=1
account A collection           kstar:plain:red count=2
account B collection           kstar:plain:red count=1
fresh login token (cross-device) same collection
historical solved P1001 before claim -> claim still true
solved-only (sync-like)        items=[]
after claim                    one item, count=1
```

测试账号、Session、奖励、绑定均已删除；生产账号数恢复为 4，奖励为 0。

### 自动测试

```text
Go: go test ./...                  PASS
Client Debug CTest                 22/22 PASS
Client Release CTest               22/22 PASS
KStarCollectionModelTest           5/5 PASS
```

### 安全边界

服务器不能从密码学上证明一次 AC 一定由 KIDE 发起。当前实现信任：

- 已认证 KIDE Token；
- 客户端提供的真实洛谷 Record ID；
- 已登录洛谷 UID；
- 终态 Accepted 的客户端事件。

本次没有绕过洛谷登录、Cookie 或网站安全机制，也没有宣称实现了不可伪造的 AC 证明。
服务器通过绑定、唯一约束、幂等和账号隔离限制错误共享，但不能替代 OJ 侧验证。

## 7. 未验证事项

- 没有用真实洛谷提交跑通一次“真实 AC → 服务器领取 → 动画皮肤 → 图鉴 X1/Xn”的完整链路。
  服务器 API 用测试 Record ID 验证，客户端 AC 链路有代码但未接真实 OJ 结果。
- 没有完成真实 KIDE 登录后的 GUI 图鉴数据截图；GUI 截图使用 `--kstars-fixture`
  的测试收藏，不冒充真实账号收藏。
- 没有验证真实 WebView2 登录后的 IDE 恢复、跨设备 GUI 和两个真实账号的 GUI 隔离。
- 没有 i3-10100 + UHD 630 帧时间、125%/150% DPI 或 900px 窄窗口实测。
- 未测试真实鼠标拖拽纵向滚动；滚轮和 Shift+滚轮已验证。
- 没有真实 UHD 630 性能数据，不虚构 FPS。
