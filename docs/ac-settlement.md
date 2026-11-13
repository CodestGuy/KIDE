# AC 结算阶段

## 1. 数据与生命周期

本次新增 [AcSettlement](<D:\KIDE\src\ac\AcSettlement.h>)，负责两件相互独立的事：

1. 当前做题会话的失败提交计数；
2. 当前 AC 奖励的结算数据快照。

### 做题会话

会话只在 [OJManager](<D:\KIDE\src\oj\OJManager.cpp>) 发出 `problemLoadFinished(true)` 后建立。该信号只在题目真正加载成功后发出；同一题重新加载也会开始新会话。

每条正式提交的最终非 AC 状态通过
[LuoguBrowserDialog](<D:\KIDE\qml\components\LuoguBrowserDialog.qml>)
中的 `recordTerminalIfEligible()` 记入会话：

- 只处理本次真实自动提交（`cloudRecordEligible && !autoPreview`）；
- 只处理终态；
- 以 `OJ/题目/Record ID` 去重；
- WA、TLE、MLE、RE、CE、OLE、Partially Accepted、Unaccepted 计数；
- Judging/Waiting/Compiling/Queued/Testing 不计；
- System Error、UKE、Unknown 等不明确状态不擅自算失败；
- 没有 Record ID 的失败请求不计；
- AC 本身不计入；
- AC 确认时冻结当前计数。

### 结算记录

现有洛谷提交流程本来就在 **已登录的 `luogu` WebView2 Profile** 中打开
`https://www.luogu.com.cn/record/<recordId>`，并通过 `extractRecord()` 读取页面
`document.body.innerText`。

本次沿用这条路径，不创建独立 HTTP 客户端、不读取 Cookie、不显示额外网页：

- `recordId` 从当前 `/record/<id>` URL 锁定；
- 时间、内存、码长从该记录页文本读取；
- 新增 C++ 的 label-anchored 解析器作为回退，避免依赖任意第一个数字；
- 记录字段通过 `acceptedReward` 信号交给 Main；
- Main 通过现有 `oj/problemId/recordId` 校验后才调用 `AcSettlement.beginReward()`；
- 迟到的记录详情通过 `updateRecordDetails(recordId, ...)` 更新，必须命中同一 Record ID。

字段缺失时保留 `std::optional` 语义。QML 显示 `—`，不会把未知值显示为 0。

### 单位

```text
时间：ms（支持 s → ms 的精确换算）
空间：KB（支持 B / MB / GB → KB）
码长：B（支持 KB / MB / GB → B）
```

## 2. 动画时序

真实事件为：

```text
starAnim.onFinished
    → confetti.startCelebration()
    → 右侧礼炮所有粒子完成发射
    → ConfettiField.rightBurstFinished
    → 180ms
    → 星星左移
    → 120ms 后分割线从中心向上下展开
    → 100ms 后四行统计淡入
    → 数字 0 → 目标值
```

`rightBurstFinished` 是“右炮发射完成”，不是“全部纸片离场”。实现位于
[ConfettiSystem](<D:\KIDE\src\effects\ConfettiSystem.h>) 和
[ConfettiQuickItem](<D:\KIDE\src\effects\ConfettiQuickItem.h>)。

星星左移只动画 `starCenterFraction`：

```text
0.50W → 0.30W
560ms, InOutCubic
```

星星的 `scale`、`rotation`、图片源均不再修改。

分割线由上下两个 Rectangle 组成，共享垂直中心：

```text
上段：height 0 → final/2，y = center - height
下段：height 0 → final/2，y = center
```

每段使用从中心到外端的透明渐变；最大 Alpha 约 35%，颜色为冷灰
`#64748B` 附近，不使用纯黑或发光。

右侧只显示四行：

```text
时间：40ms
空间：856KB
码长：113B
重试：1次
```

没有标题、卡片、说明、关闭按钮或图标。

数字由 [AcStatRow](<D:\KIDE\qml\components\ac\AcStatRow.qml>) 复用：只更新一个
`displayValue`，单位固定，结束时直接设为目标值；没有每帧创建 Text，也没有高频 Timer。

## 3. 视觉证据

完整结算，彩纸仍在：

![结算与彩纸](<D:\KIDE\docs\screenshots\ac_settlement_confetti.png>)

彩纸全部消失后的静止结算：

![静止结算](<D:\KIDE\docs\screenshots\ac_settlement_no_confetti.png>)

星星左移、分割线展开、数字中途：

![星星左移](<D:\KIDE\docs\screenshots\ac_settlement_star_left.png>)

数字从零增长过程中：

![数字增长](<D:\KIDE\docs\screenshots\ac_settlement_numbers_growing.png>)

最终结算：

![最终结算](<D:\KIDE\docs\screenshots\ac_settlement_final.png>)

## 4. 测试

- [tst_acsettlement.cpp](<D:\KIDE\tests\tst_acsettlement.cpp>)：直接 AC、单次失败、多种失败、重复回调、切题、同题重载、无 Record、未终态、跨账号、终态集合、单位换算、缺字段、错误 Record、活动奖励不可覆盖、label-anchored 记录解析。
- `tst_confetti`：右炮发射完成时仍有粒子在飞，证明触发不是等待全部离场。
- 全量 CTest：**21/21 passed**（Debug）。
- Release：**21/21 passed**。

## 5. 诚实边界

- 本次没有执行真实洛谷提交 AC。
  GUI 截图使用 `--ac-reward-demo`，其中 `AcSettlement.beginDemo()` 仅用于受控视觉测试，不是正式数据路径。
- 记录页解析器使用当前 `extractRecord()` 的真实页面文本路径，并用测试样本验证 label-anchored 回退；
  但没有在真实登录的洛谷记录页上完成一次实际 AC 到结算的端到端验证。
- 没有自动化鼠标点击关闭；点击和 Esc 共用现有 `dismiss()`。
- 没有在真实登录后的 WebView2 题面/提交上下文中验证 IDE 恢复。
- 未在 i3-10100 + UHD 630 上测量帧时间。
