# 我的 K 星

## 入口与交互

登录 KIDE 账号后，点击右上角账号徽标，在菜单中选 **我的 K 星**。  
`Esc` 或鼠标进入右上角热区后出现的“返回 IDE”可退出。IDE 客户区被一个
纯黑 `#000000` 的 QML overlay 完全覆盖，Windows 原生标题栏不在此 overlay 内。

打开时先淡入黑色（650ms），全黑后才开始星点诞生（每颗 100–1000ms 延迟，
180–420ms 淡入）。退出先熄灭星点，再淡出黑色层，最后释放 Loader；IDE 的编辑
文档、标签、滚动位置和 WebView2 会话均不销毁。

## 数据

星星直接来自 `KideAccount.solvedProblems` 的当前账号内存快照：

```text
(oj, problem_id) 去重 → difficulty → 图集 difficulty/style → KStarField
```

数量来自真实快照；加载中显示“我的 K 星 · …”，不会被当作 0 颗。没有题目时显示：

> 你的第一颗 K 星，还在等待被点亮。

难度颜色完全在客户端查表；服务器只返回数字。位置使用 user_id + oj + problem_id
的稳定哈希，重新进入不会整体洗牌。

小白星直接使用难度色的纯色核心，不再保留图集里的白色热核和浅白过渡环；
只有较大的 soft/radiant 星（`sizeFactor >= 1.08`）保留白色星核。其判定由稳定
种子生成，因此同一账号每次进入的星体大小与白核归属保持不变。大星的白核只占
少数（80 星场景约 9 颗），大部分星点是纯色发光。

## 渲染

`KStarFieldItem`（`QQuickItem`，`ItemHasContents`）在
`updatePaintNode()` 中使用一个 `QSGGeometryNode`、一个 1152×384 RGBA 图集、
一个自定义 `QSGMaterialShader`：

- 每颗星 4 顶点 / 6 索引，position + UV + alpha。
- 单批 draw call；几何和纹理跨帧复用。
- `QImage::Format_ARGB32_Premultiplied` + source-over premultiplied blend。
- 自定义材质在 `updateSampledImage()` 显式调用
  `QSGTexture::commitTextureOperations()`；这是从 `createTextureFromImage()`
  得到可采样纹理所必需的。
- 位置使用与登录粒子相同的全场运动模型：每颗星有稳定的随机方向与
  9–25px/s 的独立速度，在整个客户区内直线游动，碰到四边后反射；不再围绕
  固定点做小幅正弦漂移。星心到达客户区真实边缘（不是 sprite 半宽内缩的
  隐形矩形）即反射，光晕在窗口边缘按场景裁切。初始位置仍由用户/题目稳定哈希
  决定，窗口缩放时按比例重新映射并重新夹紧到边界；亮度呼吸由独立时间驱动。
  窗口最小化/不可见时暂停，恢复后不会累计跳跃位移。新增题目时保留已在屏幕上
  的星的当前位置和速度。
- Qt 6.8 ShaderTools 的 `qsb` 生成 `kstar.vert.qsb` / `kstar.frag.qsb`，已提交到
  `assets/kstars/`，运行时不依赖 ZIP、Python 或 ShaderTools。

## 测试 fixture

```powershell
KIDE.exe --kstars-fixture 80
```

`--kstars-fixture N` 只生成内存中的视觉测试记录（1–8 难度均分），自动打开星空，
不请求、也不写入云端。生产启动没有这个参数，因此不会出现假星。性能统计可用
`KIDE_KSTARS_PERF=1` 打开，输出每 120 帧的 avg/p95 tick 时间。

## 2026-11 验收数据（当前机器，Release）

- 80 星：frameSwapped avg 15.25ms / p95 17ms，HUD 精确显示 80。
- 500 星：avg 15.41ms / p95 17ms。
- 2000 星：p95 17ms。
- 10000 星：avg 15.25ms / p95 17ms，单几何批，未崩溃。
- 100 次打开/关闭：WorkingSet 338.1MB → 338.2MB（+0.1MB）。
- 150% DPI（当前系统）及 `QT_SCALE_FACTOR=1/2` 实际截图检查无拉伸/像素化。
- 真实 WebView2 题面打开时进入星空：原生题面完全不可见；退出后题面恢复。

这些数字是本机 Release + 当前 D3D11 后端的观测值，不代表所有集成显卡/4K 设备。
