# AC 礼炮彩纸效果

## 触发

`AcLuckyStarOverlay` 在星星的 `starAnim.onFinished` 中进入 `waiting`，随后调用
`ConfettiField.startCelebration()`。礼炮不会通过猜测固定时长启动，也不会在
`Animation.stop()` 时启动。

时间线：

```text
星星自然完成旋转/生长/回弹
        ↓
左侧 140 张彩纸在 0–140ms 内发射
        ↓ 300ms
右侧 140 张彩纸在 0–140ms 内发射
        ↓
上升、减速、旋转、翻转、风力漂移
        ↓
逐张从底部或侧边离场
        ↓
模拟自动停止，只保留幸运星
        ↓
用户点击 / Esc
        ↓
停止粒子，关闭 Overlay，恢复 IDE
```

## 渲染

- `ConfettiSystem`：纯 C++ 物理与生命周期，可在无 GUI 环境单元测试。
- `ConfettiQuickItem`：一个 `QQuickItem` + 一个 `QSGGeometryNode`。
- 顶点：`QSGGeometry::defaultAttributes_ColoredPoint2D()`，每张纸 4 顶点、6 索引。
- 材质：`QSGVertexColorMaterial`，一个批次提交全部活动纸片。
- 预分配容量：`ConfettiSystem::kMaxParticles = 400`。
- 未使用的槽位写入透明的退化四边形，几何容量和索引缓冲区固定，不在每帧重新分配。
- GUI 线程负责模拟；Scene Graph 同步阶段在互斥锁保护下读取粒子数组。
- `QTimer` 16ms 驱动，真实 `QElapsedTimer` 计算 dt；长帧拆分为最多 4 个子步。
- 全部纸片离场后停止定时器，不再每帧更新。

## 视觉参数

- 每侧 140 张；小窗口按比例降低，最大 400。
- 单色矩形，宽约 3–7 逻辑像素，长度约为宽度的 2.2–3.8 倍。
- 左下 `x≈5%`、右下 `x≈95%`，`y≈94%`。
- 初始速度约 `1.15–1.95 × 窗口高度`，向中央上方扇形喷射。
- 重力、随 age 增长的非线性阻力、全局风 + 每片独立 flutter。
- 平面旋转 + `abs(cos(flipPhase))` 投影宽度，保留最小可见宽度。
- 单张纸片自然离场，不使用固定总时长清空。

## 验证

- `tst_confetti`：左右顺序、300ms 延迟、粒子上限、自然离场、提前 stop、重复 start、
  小窗口、resize、帧率无关、颜色数量、CPU 预算。
- 本机 Debug：`confetti simulation: 0.020 ms/frame, 280 particles`。
- D3D11 实际截图：
  - `docs/screenshots/confetti_left.png`
  - `docs/screenshots/confetti_right.png`
  - `docs/screenshots/confetti_air.png`
  - `docs/screenshots/confetti_fall.png`
  - `docs/screenshots/confetti_star_only.png`

## 已知边界

- 当前真实 GUI 截图使用 `--ac-reward-demo` 模拟 AC；没有用真实洛谷 AC 重新验证。
- 鼠标点击关闭沿用原 Overlay 逻辑，未做自动鼠标点击测试。
- `QT_QUICK_BACKEND=software` 的离屏 smoke 不保证显示自定义 vertex-color 节点；
  上面的视觉截图使用 Windows 默认 D3D11 后端。
- 未在 i3-10100 + UHD 630 实机测量 GPU 帧时间；当前报告的是 CPU 模拟预算和
  D3D11 实际运行截图。
