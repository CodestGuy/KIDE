# 登录背景音乐

## 1. 资源

- 原文件：`D:\test\Menu Music.m4a`
- 集成文件：`assets/audio/login_bgm.m4a`
- 格式：M4A / AAC，44.1 kHz，立体声
- 时长：95.433 秒
- 大小：1,546,481 字节
- SHA-256：

```text
6a2355bdabd3488cefb4818bfbefe11c1a593180d2d189e3537b122198d422f8
```

集成文件与原文件 SHA-256 完全一致；没有转码、变速、变调或重新编曲。

运行时不从网络加载音乐。路径由 `QCoreApplication::applicationDirPath()` 推导：

```text
<程序目录>/assets/audio/login_bgm.m4a
```

CMake 在构建后复制到构建目录；发布脚本复制到 `D:\KIDE-Publish\assets\audio`。

## 2. 技术实现

新增 `KideLoginMusicController`，位于 `src/account/`：

- 一个长生命周期 `QMediaPlayer`
- 一个 `QAudioOutput`
- 一个 `QPropertyAnimation`（直接作用于 `QAudioOutput::volume`）
- `QSettings` 持久化
- `KMediaPlayer::Infinite` 循环

Qt Multimedia 使用 Qt 6.8.3 的 FFmpeg 后端：

```text
qt.multimedia.plugin: Loading media backend "ffmpeg"
Qt multimedia with FFmpeg version 7.1
```

没有引入第三方音频引擎，也没有使用 WebView2/HTML Audio。

## 3. 触发时序

```text
K 光线扫描结束
→ KideStartupOverlay 发出 loginPresented
→ KideLoginMusic.startForLogin()
→ 播放器从 0 开始
→ 400ms 淡入到用户目标音量
```

`loginPresented` 在 `loginView.visible = true` 的同一处发出，因此黑色启动扫描阶段不会提前出声。

认证成功只由 `KideAccountController::loginSucceeded` 触发：

- 密码登录服务器成功
- `/v1/auth/me` 继续会话成功

点击登录按钮、HTTP 请求中、失败响应均不会触发淡出。该信号同时驱动 QML 水彩动画和 C++ 音乐淡出。

```text
服务器认证成功
→ fadeOutAndStop()（450ms，OutCubic）
→ QMediaPlayer.stop()
→ 进入 IDE 后音量为 0、状态 stopped
```

淡出起始值读取 `m_audio->volume()` 的当前实际值，不假设一定已经达到目标音量。

## 4. 状态机

```text
Stopped
Starting
FadingIn
Playing
FadingOut
Paused
Error
```

约束：

- 同一时间只有一个 `QPropertyAnimation` 音量动画。
- 登录成功只触发一次淡出。
- 淡出过程中重复信号直接忽略。
- 淡入中登录成功时停止淡入，从当前值淡出。
- 播放器只创建一次；注销后重新进入登录页复用同一实例，从 0 开始。
- 退出程序时 `aboutToQuit` 停止播放器。
- 音频错误只记录日志并禁用音乐控件，不阻断登录。

## 5. 音量与静音

登录页右下角：

- 小型音量滑块（0–100%）
- 静音/恢复按钮

默认值：

```text
LoginMusic/Enabled = true
LoginMusic/Volume = 0.20
```

持久化使用 KIDE 现有 `QSettings` 配置文件：

```text
<AppConfigLocation>/settings.ini
```

由 Qt 根据运行环境解析。实测：

- 工作区 Low integrity Debug：`C:\Users\<user>\AppData\LocalLow\KIDE\KIDE\settings.ini`
- `D:\KIDE-Publish` Release：`C:\Users\<user>\AppData\Local\KIDE\KIDE\settings.ini`

键名保持 `LoginMusic/Enabled` 与 `LoginMusic/Volume`。淡出不会写回 0 音量；
保存的始终是用户目标音量。

## 6. 发布依赖

发布目录必须包含：

```text
Qt6Multimedia.dll
avcodec-61.dll
avformat-61.dll
avutil-59.dll
swresample-5.dll
swscale-8.dll
multimedia/ffmpegmediaplugin.dll
multimedia/windowsmediaplugin.dll
assets/audio/login_bgm.m4a
```

Qt 6.8.3 安装需要 Multimedia 组件。当前开发机此前缺少，已补齐同版本
`win64_mingw` 组件。发布脚本会从 `.qt/6.8.3/mingw_64` 复制这些 DLL/插件，
并复制音频资源。

## 7. 实测记录

使用 Windows 默认音频设备的系统回放峰值（`IAudioMeterInformation`）验证实际
输出，而不是只检查 `QMediaPlayer::PlayingState`。

### 首次启动

```text
KIDE login music source: D:/KIDE/build/assets/audio/login_bgm.m4a
KIDE login music duration: 95433 ms
KIDE login music state: starting
KIDE login music state: fadingIn
KIDE login music fade-in complete; output volume 0.2
KIDE login music state: playing
```

系统回放峰值约 `0.05–0.16`。

### 循环

播放超过 95 秒后：

```text
KIDE login music looped at 0 ms
```

循环期间状态保持 `playing`，没有创建第二个播放器。

### 登录失败

错误密码登录返回“用户名或密码错误”，音乐状态保持 `playing`，没有淡出或重新开始。

### 注册界面

登录 ↔ 注册切换期间状态保持 `playing`，没有新的 `source`/`starting` 日志。

### 认证成功淡出

使用有效 KIDE 会话点击“继续使用上次账号”：

```text
KIDE login music state: fadingOut
KIDE login music fade-out complete; output volume 0
KIDE login music state: stopped
```

系统回放峰值：

```text
before: 0.1044, 0.1135, 0.1036
during: 0.0643, 0.0571, 0.0520, 0.1074, 0.0755, 0.0603, 0.0382, 0.0236, 0.0106
after:  0, 0, 0
```

水彩动画在淡出开始的同一认证信号上启动。进入 IDE 后峰值为 0。

### 快速登录

在淡入尚未完成时立即使用有效会话登录：

```text
starting
fadingIn
fadingOut
```

没有出现 `playing`，也没有先跳到 0.20 再淡出；说明使用了当前实际音量。

### 停止后重新开始

使用 `--music-restart-test` 让同一控制器完成
`playing → fadingOut → stopped → starting → fadingIn → playing`，
验证停止后重新进入登录流程不会重建播放器，也不会因为上次已停止而永久无声。

注销后重新进入登录页走同一条 `loginPresented → startForLogin()` 路径；为避免
主动销毁正式 KIDE 会话，没有对正式账号执行破坏性注销测试。

### 静音与恢复

- 静音后系统回放峰值：`0, 0, 0, 0, 0, 0, 0, 0`
- 恢复后峰值恢复为约 `0.057–0.112`
- 设置写入后重启仍保持静音；按钮显示“背景音乐已静音，点击恢复”
- 音量滑块拖动到 63% 后写入 `Volume=0.6274509803921546`，无 `AccessError`

### 发布版

从 `D:\KIDE-Publish` 启动，PATH 不包含开发工程 Qt：

```text
Qt6Multimedia.dll      D:\KIDE-Publish\Qt6Multimedia.dll
ffmpegmediaplugin.dll  D:\KIDE-Publish\multimedia\ffmpegmediaplugin.dll
avcodec-61.dll         D:\KIDE-Publish\avcodec-61.dll
source: D:/KIDE-Publish/assets/audio/login_bgm.m4a
state: starting → fadingIn → playing
```

发布版系统回放峰值约 `0.05–0.09`，认证成功后峰值降到 0。

## 8. 未完成/限制

- 未使用真实 KIDE 密码完成“输入密码登录成功”的实测；已验证服务器
  `/v1/auth/me` 会话恢复成功会触发淡出，且两条路径共用同一个
  `loginSucceeded` 信号。
- 未对正式 KIDE 账号执行破坏性注销来验证注销后重播；注销路径复用同一个
  `KideStartupOverlay::loginPresented` 信号，控制器 `startForLogin()` 支持
  `Stopped → Starting` 重入，并已用 `--music-restart-test` 实测该控制器重入。
- 最小化暂停逻辑已接入窗口 `visibilityChanged`，但当前窗口的
  `visibility: Window.Maximized` 绑定使自动化最小化测试未能触发状态变化。
- 未进行人耳主观试听；使用 Windows 系统回放峰值验证了真实音频输出，并验证
  淡出/静音/循环的实际采样变化。最终听感（循环接缝和 20% 舒适度）仍需人工确认。
- 音频授权由用户提供，公开分发前需确认发行使用权。
