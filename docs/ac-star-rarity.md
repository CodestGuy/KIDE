# AC 幸运星：80/20 奖励与洛谷标准色

## 0. 重影与底部投影修复

问题不在 QML 图层。`AcLuckyStarOverlay.qml` 只有一张 `star` Image、一个白色
`glow`，没有 DropShadow、阴影 Image 或第二个星形图层。

问题来自离线 PNG：`tools/ac-star/art/compose_star_art.py` 给 Blender 渲染结果叠加了：

```text
broad shadow:   offset (18,24), Gaussian blur 28, alpha 0.20
contact shadow: offset (6,9),   Gaussian blur 8,  alpha 0.22
```

上一版 `generate_plain_stars.py` 又把 `final/star_*.png` 作为输入并保留了低 Alpha 阴影像素，
所以外部投影和柔和暗色轮廓被直接烘焙进了九张生产 PNG。原始 `final_raw/star_*.png` 的
Alpha 是干净的透明背景，没有这层投影。

修复方式：

- 九张生产 PNG 改从 `final_raw` 生成；
- 旋转 180° 让星角朝上；
- 平移主体到画布中心；
- 只使用 raw render 的 Alpha，不合成任何 shadow/contact shadow；
- 保留星体内部的高光、折面、边缘暗部和体积；
- 清理透明像素的陈旧 RGB；
- 增加 alpha/bbox/颜色验证脚本。

## 1. 奖励决策

每次有效 AC 奖励只走一次决策：

```text
selectStar(difficulty)
    roll = uniform_int(0, 99)
    roll < 20  -> SpecialPaperStar
    roll >= 20 -> PlainStar
```

实现位置：

- `AcStarAssetManager::selectStar`（[AcStarAssetManager.cpp](<D:\KIDE\src\ac\AcStarAssetManager.cpp>)）
- `AcStarAssetManager::selectStarForRoll`（确定性测试入口）
- `AcStarAssetManager::plainStar`（QRC 永久回退）

`AcLuckyStarOverlay.start()` 只调用一次 `AcStarAssets.selectStar(value)`，在播放白光前把结果写入
`star.source`。`star.source` 不是随机绑定；图片加载、窗口尺寸变化、动画回弹都不会重新抽取。

主流程原有去重保持不变：

- `LuoguBrowserDialog.acceptedRecorded` 保证同一提交上下文只发出一次 `acceptedReward`。
- `Main.onAcceptedReward` 再以 `oj/problemId/recordId` 去重，并拒绝旧题目或当前不可见题目的迟到回调。
- `AcLuckyStarOverlay.start()` 在 `state !== "idle"` 时直接返回。

同一提交不会因为重复结果回调而再次抽取；新的独立提交会重新抽取。

## 2. 概率与回退

- 80%：使用 `qrc:/qt/qml/KIDE/qml/components/ac/assets/plain_<color>.png`。
- 20%：仅在该难度的外部 `assets/paperstars/<color>/` 有可用图片时，从该颜色目录的 shuffle bag 抽取。
- 20% 分支如果目录缺失、为空、图片损坏或选中文件后来失效：直接回退对应颜色的纯色星。
- 回退不再掷第二次 20%。
- 普通分支不访问、也不消耗特殊素材的 shuffle bag。
- 特殊图片损坏时，`takeSpecialStar()` 最多重试 4 个 bag 条目，然后回退；不会无限重试。
- QML `Image.Error` 在仍处于 `flash` 阶段时还会把最终来源切到 `fallbackSource`，避免空白奖励。

## 3. 官方洛谷难度色（2026-11-13 核验）

洛谷帮助页说明了九档难度及颜色名称：
[题目难度体系](https://help.luogu.com.cn/manual/luogu/problem/difficulty)。

HEX 不是从旧资料抄的。2026-11-13 用无头 Chrome 打开当前洛谷题目列表，读取实际难度标签
`span` 的 computed style：

| 难度 | 标签 class | computed RGB | HEX |
|---|---|---|---:|
| 暂无评定 | `lcolor--grey-3` | 191,191,191 | `#BFBFBF` |
| 入门 | `lcolor--pink-3` | 254,76,97 | `#FE4C61` |
| 普及- | `lcolor--orange-3` | 243,156,17 | `#F39C11` |
| 普及 | `lcolor--gold-3` | 255,193,22 | `#FFC116` |
| 普及+/提高- | `lcolor--green-3` | 82,196,26 | `#52C41A` |
| 提高 | `lcolor--cyan-3` | 19,194,194 | `#13C2C2` |
| 提高+/省选- | `lcolor--blue-3` | 52,152,219 | `#3498DB` |
| 省选/NOI- | `lcolor--purple-3` | 157,61,207 | `#9D3DCF` |
| NOI/NOI+/CTS | `lcolor--lapis-4` | 14,29,105 | `#0E1D69` |

核验页面示例：

- <https://www.luogu.com.cn/problem/list?difficulty=1>
- <https://www.luogu.com.cn/problem/list?difficulty=2>
- <https://www.luogu.com.cn/problem/list?difficulty=3>
- <https://www.luogu.com.cn/problem/list?difficulty=5>
- <https://www.luogu.com.cn/problem/list?difficulty=6>
- <https://www.luogu.com.cn/problem/list?difficulty=7>
- <https://www.luogu.com.cn/problem/list?difficulty=8>
- <https://www.luogu.com.cn/problem/list?difficulty=0>

注意 class 名并不等于日常颜色名：红色难度实际是 `pink-3`，黄色是 `gold-3`，黑色是
`lapis-4`。因此不能只看 `--lcolor--red-3` 等主题变量。

### 旧版 KIDE 色号

`tools/ac-star/generate_star_sprites.py` / `render_final_colors.py` 的历史值：

```text
灰 #8C8C8C  红 #E74C3C  橙 #F39C12  黄 #F1C40F  绿 #2ECC71
青 #1ABC9C  蓝 #3498DB  紫 #9B59B6  黑 #2C3E50
```

这些值与当前洛谷标签并不一致，尤其红、黄、绿、青、紫、黑，且旧 PNG 的 Blender 曝光让颜色
更淡。新实现不再使用它们。

### 当前实现中的唯一色表

[LuoguDifficultyPalette.h](<D:\KIDE\src\oj\LuoguDifficultyPalette.h>) 是奖励资源、纸星目录和
OJ 难度标签的共同色表：

```cpp
{"gray",   "#BFBFBF", "lcolor--grey-3"},
{"red",    "#FE4C61", "lcolor--pink-3"},
{"orange", "#F39C11", "lcolor--orange-3"},
{"yellow", "#FFC116", "lcolor--gold-3"},
{"green",  "#52C41A", "lcolor--green-3"},
{"cyan",   "#13C2C2", "lcolor--cyan-3"},
{"blue",   "#3498DB", "lcolor--blue-3"},
{"purple", "#9D3DCF", "lcolor--purple-3"},
{"black",  "#0E1D69", "lcolor--lapis-4"}
```

`colorForDifficultyValue()` 同时决定：

- 纯色星 QRC 文件名；
- 特殊纸星目录名；
- 测试中的标准 HEX。

`SolvedProblemsRepository::difficultyColor()` 也改为读取同一张表；评测状态的颜色没有改动。

## 4. 九张纯色星的制作

生产文件：

```text
qml/components/ac/assets/plain_gray.png
qml/components/ac/assets/plain_red.png
qml/components/ac/assets/plain_orange.png
qml/components/ac/assets/plain_yellow.png
qml/components/ac/assets/plain_green.png
qml/components/ac/assets/plain_cyan.png
qml/components/ac/assets/plain_blue.png
qml/components/ac/assets/plain_purple.png
qml/components/ac/assets/plain_black.png
```

规格：

- 1024×1024 RGBA PNG；
- 透明背景；
- 同一颗原有 Blender 纸星的轮廓、折面、光照方向、表面暗部和体积；
- 一星角朝上；
- 无外部投影、无接触阴影、无分离的重影轮廓；
- 主体 bbox 统一为 `(148,172)-(877,852)`，视觉中心居中；
- 仅替换颜色，不改变动画显示尺寸。

制作方式：

[generate_plain_stars.py](<D:\KIDE\tools\ac-star\art\generate_plain_stars.py>)

1. 读取干净透明背景的 `tools/ac-star/art/final_raw/star_*.png`；
2. 旋转 180° 使一个星角朝上，并平移主体到画布中心；
3. 取其 alpha、几何遮挡和光照形成的相对亮度场；
4. 在线性 sRGB 中把亮度场归一化；
5. 以官方 HEX 对应的线性 sRGB 作为基础色；
6. 保留高光/折面，再转换回 sRGB；
7. 不使用 `final/` 中的 broad/contact drop shadow；
8. 断言不透明主体的 median RGB 精确等于官方 HEX；
9. 断言四角透明，且没有超出抗锯齿边缘的 Alpha 像素。

这不是运行时 ColorOverlay，也不是全局饱和度滤镜。基础色由官方 HEX 直接给出，几何/明暗来自
原有 Blender 渲染；这样既满足基础色准确，又不会把星形压成平面剪影。

生成的结果：

- 主体 median 与标准 HEX 完全一致；
- 高光、折面、星体内部暗部保留；
- 外部投影和底部暗影删除；
- 透明背景干净，无黑边/白边光晕；
- 旧版偏白的红、黄、绿、青、紫全部变得更鲜明；
- 黑色使用官方深蓝黑 `#0E1D69`，不是纯黑或旧 `#2C3E50`。

可重复生成：

```powershell
D:\ana\python.exe D:\KIDE\tools\ac-star\art\generate_plain_stars.py
```

生成清单：

[plain_stars_manifest.json](<D:\KIDE\tools\ac-star\art\plain_stars_manifest.json>)

透明/阴影验证：

```powershell
D:\ana\python.exe D:\KIDE\tools\ac-star\art\validate_plain_stars.py
```

验证结果：

```text
九张均为 1024x1024 RGBA
四角 Alpha = 0
九张 bbox 全部为 (148,172)-(877,852)
不透明主体之外没有超出抗锯齿范围的 Alpha 像素
主体 median 分别精确等于九个官方 HEX
```

## 5. 视觉证据

新旧对比、标准色块、白底实际尺寸：

![纯色星新旧对比](<D:\KIDE\docs\screenshots\plain_stars_comparison.png>)

九色白底总览：

![九色纯色星](<D:\KIDE\docs\screenshots\plain_stars_nine.png>)

深色背景检查（无白边、黑边或残余暗影）：

![九色深色底](<D:\KIDE\docs\screenshots\plain_stars_dark_nine.png>)

Alpha 轮廓检查：

![Alpha 轮廓](<D:\KIDE\docs\screenshots\plain_stars_alpha.png>)

实际 KIDE D3D11 渲染的九色 GUI：

![九色 GUI](<D:\KIDE\docs\screenshots\plain_stars_gui_nine.png>)

白光阶段：

![白光](<D:\KIDE\docs\screenshots\ac_plain_red_flash.png>)

旋转入场、缩放中间阶段：

![旋转入场](<D:\KIDE\docs\screenshots\ac_plain_red_entrance.png>)

旋转生长阶段：

![旋转生长](<D:\KIDE\docs\screenshots\ac_plain_red_grow.png>)

普通红星奖励（含礼炮）：

![普通红星](<D:\KIDE\docs\screenshots\ac_plain_red.png>)

特殊纸星奖励（含礼炮）：

![特殊纸星](<D:\KIDE\docs\screenshots\ac_special_red.png>)

特殊素材整体缺失时的红色回退：

![缺失素材回退](<D:\KIDE\docs\screenshots\ac_special_missing_fallback_red.png>)

## 6. 测试

`tst_acstarassets` 覆盖：

- 0、1、19 → Special；20、21、99 → Plain；
- 0..99 逐项正好 20 Special、80 Plain；
- 10,000 次受控抽样在 18%–22% 区间；
- 普通分支不消耗特殊 shuffle bag；
- 同色素材连续不重复；
- 特殊素材目录缺失/为空 → 空结果（QML 回退纯色）；
- PNG 损坏 → 有限重试后回退；
- 九种官方色表/HEX；
- 九张 QRC `plain_*.png` 路径；
- 实际 94 个纸星素材扫描仍通过。

`tst_confetti` 保持通过，礼炮行为不变。

## 7. 未验证与边界

- `KIDE_AC_FORCE_STAR=plain|special` 是内部环境变量，仅供 GUI 截图/测试，不暴露正式 UI。
- 没有执行真实洛谷提交 AC；GUI 使用现有 `--ac-reward-demo` 受控模拟入口。
- 未在真实登录后的 WebView2 题面/提交流程中验证点击关闭后的 IDE 恢复。
- GPU 帧时间未在 i3-10100 + UHD 630 上测量；星星仍是单张静态 PNG，概率仅增加一次整数判定。
- 没有修改服务器、数据库、K 星记录、洛谷提交协议或评测状态颜色。
