# 同一洛谷账号被多个 KIDE 账号使用

## 现象

`Coding_Guy2` 使用与 `Coding_Guy` 相同的洛谷登录会话提交 P1002：

- 洛谷 AC 成功；
- 巅峰之路 P1002 未点亮；
- `Coding_Guy2` 未获得 K 星；
- 随后 KIDE 的“提交”按钮点击无反应。

## 根因

### 服务端

`004_add_oj_account_bindings.sql` 有全局唯一约束：

```sql
UNIQUE (oj_code, external_uid)
```

生产数据中：

```text
Coding_Guy  -> luogu / 21272
Coding_Guy2 -> luogu / 2192698
```

`Coding_Guy2` 本次使用的是洛谷 `21272`。服务端 `verifyOJAccountBinding`
先按 `(oj_code, external_uid)` 找到 `Coding_Guy`，于是返回
`ErrBindingConflict`：

- `POST /v1/me/solved-problems` 返回 409，P1002 未落库；
- `POST /v1/kstars/claim` 返回 409，K 星未发放。

生产 Caddy 日志确认 `2026-11-14 08:11:13 UTC` 有一次
`/v1/me/solved-problems` 409。

这是错误的归属模型。KIDE 的进度和 K 星只应归属于 KIDE 账号；不同 KIDE
账号可以共用同一个洛谷账号。

### 客户端提交按钮

`SubmissionVerdictModel` 的提交判定状态按账号切换前的上下文保留。退出
`Coding_Guy` 并登录 `Coding_Guy2` 后，内联提交按钮可能仍处于上一账号的
“提交中/评测中”状态，因此按钮为禁用样式，点击没有任何反应。

`LuoguBrowserDialog` 也可能保留上一账号的自动提交上下文；同一题目再次
提交时被 `startAutoSubmission()` 的旧 phase 直接返回。

## 修复

### 迁移 007

```sql
ALTER TABLE oj_account_bindings
    DROP CONSTRAINT IF EXISTS oj_account_bindings_oj_code_external_uid_key;

ALTER TABLE oj_account_bindings
    ADD CONSTRAINT oj_account_bindings_user_oj_uid_key
    UNIQUE (kide_user_id, oj_code, external_uid);
```

每个 KIDE 账号可以各自记录同一 OJ UID，不再互相抢占。

### 服务端写入

- `RecordBoundSolvedProblem`：自动记录当前 KIDE 用户的 OJ 关联，不再因
  另一 KIDE 账号使用同一 UID 而失败；
- `UpsertOJSolvedBatch`：同样按当前 KIDE 用户建立关联；
- `ClaimKStarAward`：K 星仍然按 `(user_id, oj_platform, problem_id)` 唯一，
  同一 OJ 账号可在不同 KIDE 账号下分别获得 K 星；
- `GET /v1/oj/bindings/...`：只检查当前 KIDE 用户的绑定。

### 客户端

- `KideAccount.sessionChanged` 时重置 `SubmissionVerdict`；
- 检测到 KIDE 账号切换时取消旧的自动提交上下文；
- `startAutoSubmission()` 允许在 `Cancelled / NeedLogin / Finished` 以及
  账号已切换时重新开始；
- 不自动重试 `SubmissionUnconfirmed`，避免重复提交。

## 数据修复

`Coding_Guy2` 的原 AC 没有留下可读取的洛谷 `record_id`，因此使用生产数据库
事务恢复：

- `user_solved_problems`: `(Coding_Guy2, luogu, P1002)`；
- `kide_ac_awards`: P1002，普通橙色 K 星
  `kstar:plain:orange`，`ac_record_id` 为空；
- `oj_account_bindings`: 增加 `(Coding_Guy2, luogu, 21272)`。

这是本次故障的补发记录，不是一次新的洛谷 AC。K 星外观使用普通橙色作为
恢复奖励；原始随机外观无法还原。

## 验证

已用生产 API 创建两个临时 KIDE 账号，二者都使用洛谷 UID `21272`：

- 两个账号都成功写入 P1002 solved；
- 两个账号都成功获得 K 星；
- 两个账号的巅峰之路都返回 `luogu:P1002`；
- 验证后临时账号已删除，生产用户数恢复为 4。

本地 PGlite PostgreSQL 也完成了同样的双账号测试。

```text
Go test ./...   passed
Go vet ./...    passed
Debug CTest     24/24 passed
Release CTest   24/24 passed
```

## 部署

服务端迁移 007 和 API 已部署到 `api.kide-dev.com.cn`：

```text
health=200
schema_migrations=1..7
```

## 尚未完成

- 没有用真实洛谷会话复测提交按钮；需要用户在修复后的客户端中实际操作；
- 修复分支尚未合并 `main`，正式 Release 尚未覆盖，等待用户验收。
