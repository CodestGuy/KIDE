# KIDE Git 工作流程

## 1. 安装与仓库

- Git for Windows `2.49.0.windows.1`
- 可执行文件：`C:\Program Files\Git\cmd\git.exe`
- 项目路径：`D:\KIDE`
- 仓库根目录：`D:\KIDE`
- 主分支：`main`
- 当前基线标签：`v0.1-baseline`

本项目只建立本地仓库，没有配置远程仓库，也没有自动上传任何代码。

## 2. main 分支

`main` 用于保存经过用户确认的稳定版本或可回退基线。

未经用户确认：

- 不把实验性功能直接提交到 `main`；
- 不合并尚未验证的功能分支；
- 不重写 `main` 的历史。

## 3. 新功能开发

每个独立功能使用单独分支：

```powershell
git switch main
git switch -c feature/problem-sheet-drag
```

修复类任务：

```powershell
git switch -c fix/captcha-dialog
```

建议分支名：

- `feature/<简短功能名>`
- `fix/<简短问题名>`
- `refactor/<范围>`
- `docs/<文档主题>`

## 4. 提交检查点

在重要阶段及时提交，不要等大量修改完成后才第一次保存。

```powershell
git status
git diff
git add <需要提交的文件>
git commit -m "feat: implement drag velocity tracking"
```

提交信息建议：

```text
feat: 新功能
fix: Bug 修复
refactor: 不改变行为的重构
test: 测试
docs: 文档
```

提交前必须确认：

- 没有构建产物；
- 没有日志和临时文件；
- 没有 Cookie、Token、账号凭据；
- 没有 WebView2 用户数据；
- 必要源码和资源已经加入。

## 5. 查看历史

```powershell
git log --oneline --decorate
git show <commit-id>
git status
```

## 6. 构建与测试

功能分支完成后：

```powershell
cmake --build D:\KIDE\build --parallel 8
ctest --test-dir D:\KIDE\build --output-on-failure
```

实际 GUI 行为仍需单独验证。编译通过不能替代真实交互测试。

## 7. 合并成功功能

用户确认功能效果后：

```powershell
git switch main
git merge feature/problem-sheet-drag
```

合并后建议创建新的版本标签：

```powershell
git tag v0.2
```

## 8. 功能失败或需要回退

优先保留当前修改，再切换分支：

```powershell
git status
git stash push -m "WIP: 当前功能"
git switch main
```

需要恢复 stash 时：

```powershell
git stash list
git stash pop
```

如果要撤销一个已经提交的错误修改，优先使用：

```powershell
git revert <commit-id>
```

不要使用：

```text
git reset --hard
git clean -fd
git push --force
git branch -D
```

除非用户明确授权，并且已经确认不会丢失未提交修改。

## 9. 禁止提交的敏感内容

以下内容不得提交：

- `.env` 和任何环境变量文件；
- 洛谷账号、密码、Cookie、Session；
- `cookies.json`、`credentials.json`、`session.json`；
- WebView2 用户数据目录和 `EBWebView`；
- Token、私钥、证书文件；
- 本地构建目录、部署目录、日志和临时文件。

KIDE 的真实 WebView2 数据位于用户 AppData 下，不在项目仓库中：

```text
%APPDATA%\ContestIDE\ContestIDE\webview2\   （旧安装兼容路径；新安装使用 %APPDATA%\KIDE\KIDE\webview2\）
```

`%APPDATA%` 不属于仓库，不应复制进项目。

## 10. 本地备份的边界

本地 Git 能恢复提交历史，但不能防止硬盘损坏、系统重装或整个目录被删除。

需要额外保护时，应使用独立的私有远程仓库或离线备份，并在用户明确授权后再配置远程地址和推送。
