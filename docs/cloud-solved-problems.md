# KIDE 云端做题记录

## 范围与可信度

当前只记录用户通过 KIDE 向洛谷发起、并在洛谷官方记录页观察到明确终态
`Accepted` 的提交。HTTP 提交成功、提交记录 ID 生成、编译中、评测中、WA/CE/TLE/
Unaccepted 都不会写入云端。

数据来源是 KIDE 客户端对洛谷官方页面/记录页的观测，并由服务端按 KIDE Bearer
Token 归属到当前账号。服务端不会保存洛谷 Cookie、密码、源代码或评测日志，也不
把客户端观测结果宣称为已独立核验的防作弊成绩。

## 数据表

迁移版本：`003_add_solved_problems.sql`。

- `oj_problem_metadata(oj_code, problem_id, difficulty_value, difficulty_source,
  difficulty_updated_at)`：跨用户共享的题目元数据。
- `user_solved_problems(user_id, oj_code, problem_id, first_accepted_at, record_id,
  created_at)`：每个用户、OJ、题目的唯一通过关系。

关键约束：

```text
PRIMARY KEY (oj_problem_metadata.oj_code, oj_problem_metadata.problem_id)
PRIMARY KEY (user_solved_problems.user_id, user_solved_problems.oj_code,
             user_solved_problems.problem_id)
INDEX user_solved_problems(user_id, first_accepted_at, oj_code, problem_id)
```

难度只存数字，允许 `NULL` 表示尚未取得；`0` 是洛谷“暂无评定”的真实值。服务端
只对洛谷使用 `0..8` 校验，数据库没有全局 `BETWEEN 0 AND 8` 约束，为其他 OJ 保留
独立难度尺度。洛谷当前页面的 `difficulty` 字段与 KIDE 编码一致，解析器同时保留
未知为 `-1`，客户端 `SolvedProblemsRepository` 集中提供标签/颜色映射。

## API

认证：现有 KIDE `Authorization: Bearer <token>`；服务端从 Token 取得 user_id，
请求中不接受 user_id。

### POST `/v1/me/solved-problems`

```json
{
  "oj": "luogu",
  "problem_id": "P1001",
  "record_id": "309147697",
  "difficulty": 1
}
```

`difficulty` 可省略或为 `null`。同一用户/同一 OJ/同一题重复请求返回 200 而不新增；
首次请求返回 201。写入使用 `INSERT ... ON CONFLICT DO NOTHING`，共享元数据首次
非空难度写入后不会被后续客户端覆盖。`first_accepted_at` 是服务器首次确认/接收
时间，不伪称洛谷远程首次 AC 时间。

### GET `/v1/me/solved-problems?limit=200&cursor=...`

默认 200，最大 500；按 `first_accepted_at, oj_code, problem_id` 稳定排序，使用
游标分页，只返回当前认证用户的数据。

## 客户端

- `SolvedProblemsRepository`：当前账号内存模型，提供 `isSolved`、`difficulty`、
  `acceptedAt`、按 OJ 列表/计数和难度展示映射。
- `KideAccountController`：KIDE 登录/会话恢复后异步拉取全部分页；AC 后写入轻量
  待同步队列并异步上传。
- 队列位于应用数据目录的 `solved-pending.json`，按 KIDE user UUID 隔离，原子写入，
  最多 500 条；不含 Token、密码、Cookie、源代码。
- 洛谷提交开始即捕获 KIDE 用户名；终态返回时若账号已切换则丢弃，避免串号。
- 服务不可达/5xx/429 使用有限指数退避；退出登录会取消未完成请求并清空内存模型，
  但保留该账号已持久化的待上传元数据，供下次登录重试。

## 部署与备份

生产迁移前已备份到 `/opt/kide/backups/pre-solved-*.dump`，并用
`pg_restore --list` 校验。迁移仅新增表/索引，不修改 `users`、`sessions`、
`user_data`，不使用 `docker compose down -v`，不删除数据卷。

恢复演练应使用独立数据库，例如：

```bash
createdb -U kide kide_restore_test
pg_restore -U kide -d kide_restore_test --no-owner /path/to/pre-solved.dump
psql -U kide -d kide_restore_test -c 'SELECT count(*) FROM users;'
dropdb -U kide kide_restore_test
```

## 已知边界

- 没有洛谷账号绑定或独立提交记录校验，因此记录属于“KIDE 客户端观测的 AC”，
  不能用于防作弊公开排行榜。
- 服务器目前只接受 `luogu`；新增 OJ 时必须单独提供题号规则和难度尺度，不能套用
  洛谷 `0..8`。
- 服务端会缓存首个非空难度；难度后续调整需要另做受控刷新流程。
