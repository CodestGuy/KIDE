# AC 重复通过字标与四角消退

## 1. 结果分流

真实提交上下文由 [Main.qml](<D:\KIDE\qml\Main.qml>) 判断：

```text
cloudRecordEligible == false          → 预览，不领取，保留本地演示星
cloudRecordEligible && 未登录 KIDE/UID → OJ 成功，显示 ACCEPTED(unconfirmed)
云 AC + KIDE 登录 + UID              → 白光后等待服务器
```

服务器领取结果：

```text
ok && newlyAwarded == true  → 服务器 skinId 对应的幸运星，awardOutcome=new
ok && newlyAwarded == false → ACCEPTED，awardOutcome=repeat
失败/超时                    → ACCEPTED，awardOutcome=unconfirmed
```

`unconfirmed` 不会增加客户端收藏，也不会被当作 `repeat`。服务器最终确认由
[KStarClient.cpp](<D:\KIDE\src\kstars\KStarClient.cpp>) 的幂等重试和收藏刷新完成。

## 2. 两个独立主体

[AcLuckyStarOverlay.qml](<D:\KIDE\qml\components\ac\AcLuckyStarOverlay.qml>)
不再让 ACCEPTED 和星星共享一个 `subjectLayer`。它们是两个独立兄弟：

```text
StarImage                 ACCEPTED Text
  x = center - width/2      x = center - width/2
  y = center                 y = center
  rotation / scale          scale (no rotation)
```

不是父子关系，也没有共同的 `width` 绑定。ACCEPTED 的存在不会参与星星的布局、
旋转、缩放或可见性。

两种奖励只共用以下流程：

- 白光；
- 礼炮；
- `starCenterFraction 0.50 → 0.30` 左移；
- 分割线；
- 时间/空间/码长/重试；
- 数字增长；
- 点击退出；
- `AcSettlement` 本次提交数据快照。

星星使用原始代码：

```qml
Image {
    id: star
    x: root.width * root.starCenterFraction - width / 2
    y: (root.height - height) / 2
    opacity: 0
    scale: 0.12
    rotation: root.entranceAngle
}
```

`starAnim` 的构造仍然是：

```text
entranceAngle -330 → 0       860ms OutQuart
opacity 0 → 1               220ms OutCubic
scale 0.12 → 1.05           700ms OutCubic
scale 1.05 → 1.0            160ms InOutQuad
```

ACCEPTED 单独使用 `acceptedAnim`，两者不会互相调用。

## 3. ACCEPTED 美术

- 文案严格 `ACCEPTED`；
- 颜色 `#52C41A`；
- `Segoe UI`，Bold；
- 字距 2.2；
- 字号 `clamp(58, width * 0.045, 92)`；
- 单层矢量 `Text`，没有截图或位图缩放；
- 无旋转、无勾号、无副标题、无绿色面板或光晕。

出现：

```text
scale 0.15 → 1.055   470ms OutCubic
opacity 0 → 1        220ms OutCubic
scale 1.055 → 1.0    150ms InOutQuad
```

完成后进入原有礼炮和结算流程。

## 4. 四角消退

技术：

- [corner_dismiss.frag](<D:\KIDE\assets\kstars\corner_dismiss.frag>)
- [corner_dismiss.frag.qsb](<D:\KIDE\assets\kstars\corner_dismiss.frag.qsb>)
- `ShaderEffect` 是唯一的全屏白色层；
- QSB 资源：`qrc:/kstars/corner_dismiss.frag.qsb`；
- QSB 使用 Qt 6.8.3 `qsb --qt6` 生成；包含 GLSL 100/120/150、HLSL 50、MSL 12；
- 透明像素真实露出 QML 客户区，不是把白色改成黑色；
- Windows 原生标题栏不在 Overlay 内。

Shader 数学：

```text
d = 到最近角的距离
radius = progress² × (0.5 × diagonal + feather) - feather
alpha = smoothstep(radius, radius + feather, d)
```

参数：

```text
duration = 400ms
feather  = 24 logical px
easing   = InOutCubic
```

输出为预乘 Alpha 白色：

```glsl
fragColor = vec4(alpha, alpha, alpha, alpha);
```

因此边缘与底层内容混合时没有黑边。

## 5. 退出生命周期

点击或 Esc：

```text
WaitingForDismiss
  → Closing
  → 前景 210ms 淡出
  → 白色 progress 0→1 / 400ms
  → 停止礼炮发射
  → 彩纸随前景 opacity 淡出
  → state=idle
  → 停止粒子系统 / 清理 AcSettlement
  → dismissed() → IDE 焦点恢复
```

- `Closing` 期间 `MouseArea` 继续覆盖全屏，透明角也不能点穿。
- 重复点击被 `state !== waiting` 忽略。
- 进入 Closing 会停止结算 Timer、左移、分割线、数字，以及尚未触发的后续阶段。
- `stopEmission()` 抑制右炮和尚未释放的纸片；已飞纸片保留到整体退出结束。
- 未更改原本“只在 Waiting 阶段接受关闭”的规则。

## 6. 验证截图

以下均为 `--ac-reward-demo` / `--ac-reward-demo-repeat` 受控 GUI 演示，不是真实洛谷 AC。

### ACCEPTED 生长

![ACCEPTED 小尺寸](<D:\KIDE\docs\screenshots\ac_accepted_growth_1.png>)

![ACCEPTED 中间尺寸](<D:\KIDE\docs\screenshots\ac_accepted_growth_2.png>)

### ACCEPTED 完整结算

![ACCEPTED 结算](<D:\KIDE\docs\screenshots\ac_accepted_final.png>)

### 首次 K 星回归

![幸运星回归](<D:\KIDE\docs\screenshots\ac_star_regression.png>)

### 四角消退连续阶段

![退出 100ms](<D:\KIDE\docs\screenshots\ac_exit_100.png>)

![退出 250ms 四角露出](<D:\KIDE\docs\screenshots\ac_exit_250.png>)

![退出 350ms 中央剩余](<D:\KIDE\docs\screenshots\ac_exit_350.png>)

![退出 500ms IDE 恢复](<D:\KIDE\docs\screenshots\ac_exit_500.png>)

截图底部是测试模式登录页，不是已登录 IDE；真实 WebView2 恢复未验证。

## 7. 旋转卡顿修复

用户实际观看测试时发现星星旋转/放大阶段只有几帧。定位到的回归点：

- 退出用的全屏 `ShaderEffect` 在 flash/star 阶段仍然可见；
- `subjectLayer` 在星星模式下仍然绑定了 ACCEPTED 的 `implicitWidth`。

修复：

- 星星与 ACCEPTED 拆成独立兄弟 Item，星星恢复原始直接 `Image` 代码；
- flash/growth/cannon/settlement 阶段只使用普通白色 `Rectangle`；
- `ShaderEffect` 只在 `Closing` 阶段显示，入口时白色层切换到 Shader 且 progress=0，视觉上完全连续；
- 星星模式不再有共享 `subjectLayer` 宽度或 ACCEPTED 布局依赖；
- Shader 在正常展示阶段不参与采样，不产生每帧全屏片元开销。

### 真实账号的第二个卡顿来源：异步皮肤纹理

真实账号走服务器领取路径时，皮肤 URL 在服务器确认后才写入 `Image.source`。
特殊纸星原图为 1024px 外部 PNG，`asynchronous: true` 时可能直到动画后段才完成解码，
于是用户只看到“斜着的第一帧 + 最终正立的最后一帧”。

修复：

- 在 `Image.status === Image.Ready` 之前不启动 `starAnim`；
- 不在白光 flash 结束前启动星星动画；
- 白光保持，最多等待 2 秒；
- 2 秒仍未就绪则使用纯色回退并启动，避免无限白屏；
- 星星以 `opacity = 0.001` 参与 flash 阶段渲染，提前完成纹理上传；
- `Image.Error` 时使用 QRC 纯色回退，不改变服务器永久 `skinId`；
- 动画开始后不再切换纹理。

使用真实特殊纸星 `red_star_1.png` 的受控帧：

![特殊星小尺寸](<D:\KIDE\docs\screenshots\ac_special_star_growth_1.png>)

![特殊星放大中](<D:\KIDE\docs\screenshots\ac_special_star_growth_2.png>)

服务端 pending → applyAwardSkin 路径的受控帧：

![pending 特殊星小尺寸](<D:\KIDE\docs\screenshots\ac_pending_star_growth_1.png>)

![pending 特殊星放大中](<D:\KIDE\docs\screenshots\ac_pending_star_growth_2.png>)

修复后在同一台 Windows 测试机上用 `FrameAnimation` 实测：

```text
--ac-reward-demo 1 --ac-reward-demo-fps

AC_FPS frames=165 avg_ms=8.29 max_ms=8.89 approx_fps=120.6
```

这是 flash + 星星旋转/生长阶段的 165 个实际渲染帧；当前显示环境约为 120Hz。
最慢帧 8.89ms，没有出现几十毫秒的单帧尖峰。

使用真实特殊纸星 `red_star_1.png` 时：

```text
AC_FPS frames=165 avg_ms=8.27 max_ms=8.90 approx_fps=121.0
```

服务端 pending → applyAwardSkin 的模拟路径：

```text
AC_FPS frames=165 avg_ms=8.25 max_ms=8.83 approx_fps=121.3
```

该结果来自当前测试主机，**不是** i3-10100 + UHD 630 的性能数据。

## 8. 测试

- `tst_confetti` 新增 `stopEmissionKeepsCurrentParticlesAndSuppressesTheRightCannon`；
- Debug CTest：22/22；
- Release CTest：22/22；
- `ui_smoke` 通过；
- 受控 GUI 演示：
  - 首次星形；
  - ACCEPTED 生长/结算；
  - 实际 auto-dismiss 四角退出帧；
  - 退出后无残留白点/彩纸。

## 9. 未验证

- 真实洛谷 AC 的服务器 `newlyAwarded=false` 端到端；
- 真实登录 KIDE + 洛谷后的 WebView2 四角显露；
- 真实 IDE 编辑器/题面在四角中的最终视觉；
- 实际鼠标双击/提前点击压力测试（代码有状态保护，但未自动化）；
- i3-10100 + UHD 630 的 FPS/CPU；
- 125%/150% DPI 和窄窗口。
