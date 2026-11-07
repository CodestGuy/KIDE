# KIDE Agent 开发规范

本文件适用于在 `D:\KIDE` 中工作的 DSH/代理开发者。

## 项目名称

本项目正式名称为 **KIDE**。未来所有新代码、UI 文案、文档、提交报告和项目描述必须使用 KIDE，不得继续使用 ContestIDE 作为当前软件名称。历史 Git 提交和明确标注的历史验证记录可以保留旧名称。

## Git 前置检查

修改前先执行：

```powershell
git status
git branch --show-current
git log --oneline -5
```

- 确认当前分支和未提交修改。
- 不覆盖用户未提交的工作。
- 不删除 `.git`。
- 不执行 `git reset --hard`、`git clean -fd`、`git branch -D` 或强推，除非用户明确授权且已确认安全。

## 分支策略

- `main`：用户确认的稳定版本/基线。
- 新功能：`feature/<name>`。
- Bug 修复：`fix/<name>`。
- 重构：`refactor/<scope>`。
- 文档：`docs/<topic>`。

大规模修改前必须创建独立分支。不要直接在 `main` 上做实验性开发。

## 检查点

在以下阶段创建提交：

- 完成一个可编译的小阶段；
- 完成一个独立修复；
- 完成一次 UI/交互改动；
- 完成测试或文档更新。

提交前检查暂存区，避免把构建产物和敏感信息带入历史。

## 验证

修改后至少执行：

```powershell
cmake --build D:\KIDE\build --parallel 8
ctest --test-dir D:\KIDE\build --output-on-failure
```

涉及 GUI、WebView2、洛谷登录/提交的修改，必须明确说明哪些交互已验证、哪些未验证。不能把编译成功当作交互测试通过。

## 合并规则

- 功能分支完成并通过测试后，向用户报告分支名、提交 ID 和测试结果。
- 等用户确认效果后再合并到 `main`。
- 未经用户确认，不自动合并 `main`。
- 失败分支可以保留用于分析，不强制删除。

## 敏感信息

绝不提交：

- 洛谷账号密码、Cookie、Session；
- `.env`、Token、私钥、证书；
- WebView2 用户数据、`EBWebView`；
- `cookies.json`、`credentials.json`、`session.json`。

WebView2 数据位于用户 AppData，不属于仓库。

## 回退

优先使用不会丢历史的方式：

```powershell
git switch main
git revert <commit-id>
```

如有未提交修改，先确认或安全 stash，不要直接丢弃。
