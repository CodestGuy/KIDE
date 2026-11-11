# 登录界面精简与登录偏好

## 标题栏

主窗口标题固定为：

```text
KIDE
```

实现位置：`qml/Main.qml` 的 `ApplicationWindow.title`。不再绑定文件名、未保存状态或版本号。
文件名和修改状态仍显示在 IDE 内部标签区域。

## 登录页精简

删除：

- “登录以继续”
- “通过 KIDE 安全账号服务登录”
- “继续使用上次账号”按钮及 `continueSessionRequested` 信号
- 对应 KideStartupOverlay 的 `onContinueSessionRequested` 连接

保留：

- 登录标题
- 用户名/密码输入与密码显示、隐藏
- 登录按钮
- 注册入口
- 必要的校验和错误提示

启动时不再自动请求 `/me` 或自动跳过登录页；即使存在有效本地 Session Token，也必须由用户点击登录。

## 记住账号与记住密码

两个自绘复选框：

```text
□ 记住账号    □ 记住密码
```

- 默认都不勾选。
- 勾选记住密码自动勾选记住账号。
- 取消记住账号同时取消记住密码。
- 登录成功后只保存本次表单值。
- 登录失败、网络失败不会写入密码凭据。
- 用户名修改时，若密码来自另一个账号的自动填充，会立即清空。
- 重新输入已记住的完整用户名时，可在编辑完成后重新填充对应密码。
- 密码仍以遮挡方式显示。

### QSettings

文件：

```text
<QStandardPaths::AppConfigLocation>/settings.ini
```

键：

```text
Login/RememberAccount
Login/RememberPassword
Login/RememberedUsername
```

只保存非敏感偏好和用户名，不保存密码。

### Windows Credential Manager

凭据目标：

```text
KIDE/login/password/<server-authority>/<username>
```

与现有会话 token 完全分离：

```text
KIDE/session/token
```

- 使用 `CredWriteW` / `CredReadW` / `CredDeleteW`。
- 类型 `CRED_TYPE_GENERIC`，`CRED_PERSIST_LOCAL_MACHINE`。
- 密码不进入 QSettings、INI、日志或命令行。
- Credential Manager 失败时返回空/失败，不降级为明文。
- 注销只撤销后续会话和 token，不删除用户主动记住的密码。
- 取消“记住密码”或“记住账号”时删除对应凭据。

公共 Win32 包装位于 `KideCredentialStore`，会话 token 和登录密码共用，避免重复实现。

## 邮箱验证 UI

注册页删除：

- 邮箱验证码输入框
- 发送验证码按钮
- 邮箱验证状态
- 邮箱验证即将开放提示

保留电子邮箱输入框且仍为必填。服务端继续把未验证邮箱的
`email_verified_at` 保持为 NULL；注册目标用户实测为 NULL。

## KIDE 账号菜单

点击右上角 KIDE 用户名只显示：

```text
我的K星
退出登录
```

使用与 OJ 菜单一致的 `Popup.Item`，固定在用户名下方；没有标题、邮箱、UUID、分隔线或状态小字。
OJ 菜单保持不变。

## 实测

- 登录页：说明文字和继续按钮已删除；两个复选框布局正常。
- 注册页：邮箱保留，邮箱验证 UI 全部消失。
- 标题栏：登录页、IDE、新建文件后均为 `KIDE`。
- 一次性 KIDE 测试账号：
  - 注册成功；数据库 `email_verified_at` 为 NULL。
  - 勾选两项并登录成功；QSettings 写入偏好，Credential Manager 写入 15 字节密码凭据。
  - 关闭并重启：用户名和密码自动填充，页面停留等待用户点击登录。
  - 手动修改用户名：密码立即清空。
  - 注销：服务端会话撤销，返回登录页，已记住的用户名/密码仍在。
  - 取消记住账号：偏好清除，凭据删除；重启后两项均未勾选、字段为空。
- KIDE 菜单：只有“我的K星”“退出登录”，位置正确；“我的K星”可打开。
- OJ 菜单：仍包含“同步K星”“退出登录”。
- Debug CTest：17/17
- Release CTest：17/17
- 测试账号与凭据已清理，测试前正式 KIDE 会话 token 已恢复。

## 未覆盖

- 未模拟 Windows Credential Manager 服务整体不可用的系统级故障；代码路径会返回空/失败且不落明文。
- 未对正式账号执行注销；使用一次性测试账号完成注销/恢复测试。
- 登录失败不会调用密码保存逻辑，但未单独用错误密码覆盖已有有效凭据做破坏性测试。
