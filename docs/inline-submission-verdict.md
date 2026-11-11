# 递交按钮内联评测状态

## 目标

洛谷远程提交的进度和最终结果直接显示在顶部“递交”按钮上。原来的右上角评测卡片已删除。

## 删除的旧 UI

- `qml/components/RemoteJudgePanel.qml`
- `Main.qml` 中对 `RemoteJudgePanel` 的实例化
- 旧的评测卡片关闭、取消、记录号、分数和耗时展示

保留远程提交、WebView2、记录轮询、AC 识别和 K星 AC 自动记录链路。

## 状态模型

`SubmissionVerdictModel`（C++）是按钮显示状态的唯一来源。WebView2 提交流程仍然持有真实业务状态，QML 只把以下属性投影给模型：

```text
autoPhase
judgeStatus
autoMessage
autoProblemId
OJ.problemId
OJ.platformId
autoActive
```

按钮状态不依赖旧评测卡片是否可见。

## 状态与颜色

| 状态 | 文字 | 背景 |
|---|---|---|
| 默认 | 递交 | 原按钮样式 |
| 提交中 | 提交中 | `#232A35` 中性忙碌色 |
| 进行中 | Judging | `#14558F` |
| Accepted | AC | `#52C41A` |
| Wrong Answer | WA | `#E74C3C` |
| Runtime Error | RE | `#9D3DCF` |
| Compile Error | CE | `#FADB14` |
| Time Limit Exceeded | TLE | `#052242` |
| Memory Limit Exceeded | MLE | `#052242` |
| Output Limit Exceeded | OLE | `#052242` |
| 未知/其他终态 | UKE | `#0E1D69` |

文字颜色：

- AC 使用深色文字以保持绿色背景上的可读性。
- CE 使用深色文字。
- WA、RE、TLE、MLE、OLE、Judging、UKE 使用浅色文字。

`Waiting`、`Pending`、`Compiling`、`Running`、`Queuing`、`Testing` 等未结束状态统一显示
`Judging`。只有明确读取到 `Accepted` 才显示 AC，HTTP 200 或普通提交成功不会触发 AC。

## 时间规则

- AC 常驻，直到切换题目、切换 OJ 或发起新提交。
- 非 AC 终态显示 `2500ms` 后恢复“递交”。
- 提交中、Judging 期间按钮不可重复触发。
- AC 和非 AC 终态下允许直接重新提交。
- 新提交会停止旧的非 AC 恢复计时器；旧计时器不会覆盖新状态。
- 启动提交后 4 秒内没有收到任何 WebView2 阶段事件时，按钮恢复默认，避免按钮永久停留在“提交中”。

## 题目与异步安全

- `OJ.problemChanged`、`OJ.platformChanged` 和洛谷退出登录会立即重置按钮。
- 每次提交保存当前题目和平台；回调的题目/平台不匹配时直接忽略。
- `SubmissionVerdictModel` 记录任务代次和提交题目，切题后的旧结果不能更新新题按钮。
- WebView2 侧增加 `autoGeneration`：提交结束状态读取和提交按钮点击回调只在代次仍匹配时生效。
- 切换题目时，如果旧任务已经有远程提交，旧任务可能仍在洛谷继续评测；新提交会脱离旧 UI 追踪，
  但不会主动撤销远程提交。
- 同一题目已经发出提交但结果未确认时，仍保留“不盲目自动重发”的保护。

## 错误反馈

网络失败、页面加载超时、需要登录、需要人工处理、提交未确认等属于流程错误，不是 WA/CE/TLE。
这些情况：

- 按钮恢复“递交”。
- 通过现有 Toast 显示简短原因。
- 不伪造 AC。
- 不永久禁用按钮。

评测轮询超时会把状态置为 Unknown，按钮短暂显示 UKE 后恢复，不会无限 Judging。

## K 星

`LuoguBrowserDialog.acceptedSubmission` 和
`KideAccount.recordAcceptedProblem` 链路未修改。按钮显示层的删除和切题重置不会写入或清除云端
AC 记录；只有真实终态 Accepted 仍会触发现有的 K 星自动记录。

## 测试

- `tst_submission_verdict`：默认、提交中、Judging、AC 常驻、非 AC 恢复、颜色映射、旧计时器、
  切题重置、旧结果忽略、网络错误恢复。
- GUI：正常递交按钮、提交中、Judging、AC、WA、WA 自动恢复、切题重置均已截图验证。
- Debug/Release CTest：18/18。

### 真实洛谷提交限制

当前测试会话的 WebView2 控制器创建失败：

```text
WebView2 控制器创建失败：0x800700AA
```

因此本会话无法完成真实洛谷提交。按钮状态的 GUI 截图使用本地状态帧驱动，状态映射与业务阶段
来自同一模型；真实 AC/非 AC 需要 WebView2 环境恢复后重新验证。该失败不是本次 QML 修改造成的，
`--webview2-probe` 独立探测也同样失败。
