# K 星发现宣告

本次只在现有 AC 奖励层上增加一条新 K 星发现宣告。白光、幸运星、
ACCEPTED、礼炮、分割线、结算数字和四角退出均保持原实现。

## 触发规则

服务器 `KStars.claim` 返回后，只有同时满足：

```text
ok == true
newlyAwarded == true
skinKind ∈ { plain, special }
```

才设置宣告类型。

| 状态 | 中央主体 | 上方宣告 |
|---|---|---|
| 首次获得普通 K 星 | 普通纯色幸运星 | 你找到了一颗新的K星！ |
| 首次获得特殊 K 星 | 特殊主题纸幸运星 | 你找到了一个独特K星！ |
| 重复 AC | ACCEPTED | 无 |
| 奖励未确认 | ACCEPTED | 无 |

`skinKind` 来自官方皮肤 Manifest：

```text
KStarClient::skinKind(skinId)
  -> KStarCollectionModel::kindForSkin(skinId)
```

不根据图片文件名猜普通/特殊。未确认、重复 AC、没有 KIDE/OJ 身份、
奖励服务器失败都不会显示发现宣告。

特殊 K 星素材缺失时，服务器 `skinId` 不变；视觉继续使用现有安全回退。
宣告保留服务器确认的特殊收藏身份。

## 视觉

位置：

```text
水平：客户区水平中心
垂直：0.17 * 客户区高度
```

文本宽度用 `implicitWidth`，通过
`anchors.horizontalCenter: parent.horizontalCenter` 居中；不依赖左边距估算。

字体：

```text
Microsoft YaHei UI
DemiBold
字号 = clamp(width * 0.0175, 23, 30)
letterSpacing = 0.4
```

普通文案：

```text
正文  #304052
重点  #29865F
你找到了一颗新的K星！
```

特殊文案：

```text
正文  #304052
重点  #B18438
你找到了一个独特K星！
```

使用单行 `Text.StyledText`，仅对重点短语使用 `<font color>`。
没有背景卡片、徽章、勾号、奖杯、外发光或额外粒子。

## 入场动画

```text
opacity        0 → 1        300ms  OutCubic
垂直偏移      +12px → 0     460ms  OutCubic
整体缩放      0.965 → 1.0   460ms  OutCubic
```

结束后永久停止，不循环、不闪烁。

普通和特殊使用同一条 `announcementAnim` 时间轴；特殊只改变重点文字颜色，
没有第二套动画。

## 与结算同步

`statsDelayTimer` 的同一个回调里执行：

```qml
root.settlementStatsVisible = true
statsRevealAnim.restart()
root.revealAnnouncement()
```

因此上方宣告与右侧统计标签在同一个 GUI 帧开始出现。
没有独立的 `AC 后 N 毫秒` 宣告计时器。

网络评测详情延迟不影响宣告：右侧缺失数据按既有占位规则显示，
宣告只依赖服务器确认的奖励结果。

## 退出

点击关闭时：

- `announcementAnim.stop()`；
- `rewardAnnouncement.opacity` 纳入现有 210ms 前景淡出；
- 四角 Shader 400ms 消退；
- `onStateChanged(idle)` 清空宣告类型、文字透明度和偏移。

关闭过程中不会重新启动入场动画，也不会把本次文案带进下一次奖励。

## 防重复

`announcementShown` 在奖项开始时重置，入场上浮只允许一次。
统计重算、窗口尺寸变化和 QML 属性重新求值都不会再次触发。

## 修改文件

- `qml/components/ac/AcLuckyStarOverlay.qml`
- `qml/Main.qml`
- `src/kstars/KStarClient.h`
- `src/kstars/KStarCollectionModel.h`
- `src/kstars/KStarCollectionModel.cpp`
- `tests/tst_kstarcollection.cpp`
- `src/main.cpp`（test-only demo 参数）

没有新增 QML 组件，没有修改服务器、数据库、概率或皮肤数据。

## 验证截图

普通最终：

![普通宣告](<D:\KIDE\docs\screenshots\ac_announcement_plain.png>)

特殊最终：

![特殊宣告](<D:\KIDE\docs\screenshots\ac_announcement_special.png>)

宣告与统计同时处于入场中段：

![同步入场](<D:\KIDE\docs\screenshots\ac_announcement_mid.png>)

重复 AC，无宣告：

![重复 AC](<D:\KIDE\docs\screenshots\ac_announcement_repeat.png>)

点击关闭，宣告参与前景淡出：

![退出](<D:\KIDE\docs\screenshots\ac_announcement_exit.png>)

150% 缩放：

![150% DPI](<D:\KIDE\docs\screenshots\ac_announcement_150.png>)

服务端 pending 路径：

![pending 普通](<D:\KIDE\docs\screenshots\ac_announcement_pending_plain.png>)

![pending 特殊](<D:\KIDE\docs\screenshots\ac_announcement_pending_special.png>)

## 测试

```text
Debug   CTest 22/22 passed
Release CTest 22/22 passed
```

GUI 已验证普通、特殊、pending、重复 AC、统计同步、退出和 125%/150% 缩放。

真实洛谷账号的完整 OJ AC 领取未在本轮重新提交验证；业务逻辑与
`newlyAwarded`、`skinId`、`newlyAwarded=false` 分支保持原实现。
