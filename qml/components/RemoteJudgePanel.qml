import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ContestIDE 1.0

// Native submission/judge status card.  The official WebView2 page stays
// hidden during the normal flow; this card is the user-visible state machine.
Rectangle {
    id: root

    property var browser
    property bool dismissed: false

    readonly property bool active: browser && browser.autoActive && !dismissed

    function phaseLabel() {
        if (!browser)
            return "未开始"
        switch (browser.autoPhase) {
        case "PreviewReady": return "后台已准备"
        case "CaptchaRequired": return "需要图片验证码"
        case "CaptchaDisplayed": return "请在官方验证码区域输入"
        case "CaptchaLoading": return "刷新验证码"
        case "CaptchaReady": return "等待输入验证码"
        case "CaptchaVerifying": return "验证中"
        case "CaptchaRejected": return "验证码错误"
        case "CheckingSession": return "检查登录中"
        case "OpeningOfficialPage": return "后台打开提交页"
        case "WaitingForEditor": return "等待编辑器"
        case "FillingCode": return "填写代码中"
        case "VerifyingSubmission": return "校验代码"
        case "TriggeringSubmit": return "正在提交"
        case "AwaitingConfirmation": return "等待洛谷接收"
        case "WaitingForJudge": return "等待评测"
        case "Judging": return "正在评测"
        case "Finished": return "评测完成"
        case "NeedLogin": return "需要登录"
        case "VerificationRequired": return "需要安全验证"
        case "CaptchaExtractionFailed": return "验证码提取失败"
        case "ManualRequired": return "需要人工操作"
        case "SubmissionUnconfirmed": return "提交未确认"
        case "Failed": return "提交失败"
        case "Cancelled": return "已取消"
        default: return "准备中"
        }
    }

    function statusColor() {
        if (!browser)
            return Theme.textMuted
        switch (browser.judgeStatus) {
        case "Accepted": return Theme.success
        case "WrongAnswer":
        case "CompileError":
        case "RuntimeError": return Theme.error
        case "TimeLimitExceeded":
        case "MemoryLimitExceeded": return Theme.warning
        default:
            if (browser.autoPhase === "Judging" || browser.autoPhase === "WaitingForJudge")
                return Theme.accent
            return Theme.textSecondary
        }
    }

    Connections {
        target: browser
        function onAutoActiveChanged() {
            if (browser && browser.autoActive)
                root.dismissed = false
        }
    }

    visible: active
    width: 410
    implicitHeight: cardColumn.implicitHeight + 28
    radius: Theme.radiusLarge
    color: Theme.surface
    border.width: 1
    border.color: Theme.borderStrong
    z: 200

    Behavior on opacity {
        NumberAnimation { duration: Theme.durationNormal }
    }

    ColumnLayout {
        id: cardColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 14
        spacing: 7

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                width: 7
                height: 7
                radius: 3.5
                color: root.statusColor()
            }
            Text {
                text: "洛谷远程评测"
                color: Theme.textPrimary
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }
            Item { Layout.fillWidth: true }
            Text {
                text: root.phaseLabel()
                color: root.statusColor()
                font.pixelSize: 10
            }
            AbstractButton {
                width: 22
                height: 22
                text: "×"
                enabled: !root.browser || !root.browser.autoSubmitTriggered
                         || root.browser.autoPhase === "Finished"
                         || root.browser.autoPhase === "CaptchaExtractionFailed"
                         || root.browser.autoPhase === "ManualRequired"
                         || root.browser.autoPhase === "Failed"
                         || root.browser.autoPhase === "Cancelled"
                         || root.browser.autoPhase === "SubmissionUnconfirmed"
                onClicked: {
                    if (root.browser) {
                        if (root.browser.captchaActive)
                            root.browser.cancelCaptcha()
                        root.browser.dismissAutoCard()
                    }
                    root.dismissed = true
                }
                contentItem: Text {
                    text: "×"
                    color: parent.enabled ? Theme.textSecondary : Theme.textMuted
                    font.pixelSize: 16
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: null
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
        }

        Text {
            Layout.fillWidth: true
            text: root.browser
                  ? (root.browser.autoProblemId.length > 0
                     ? root.browser.autoProblemId
                       + (root.browser.autoProblemTitle.length > 0
                          ? " · " + root.browser.autoProblemTitle : "")
                     : "等待题目")
                  : ""
            color: Theme.textSecondary
            font.pixelSize: 11
            elide: Text.ElideRight
        }

        Text {
            Layout.fillWidth: true
            text: root.browser ? root.browser.autoMessage : ""
            color: Theme.textPrimary
            font.pixelSize: 11
            wrapMode: Text.Wrap
            lineHeight: 1.3
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.border
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            BusyIndicator {
                visible: root.browser && (root.browser.autoPhase === "CheckingSession"
                         || root.browser.autoPhase === "OpeningOfficialPage"
                         || root.browser.autoPhase === "WaitingForEditor"
                         || root.browser.autoPhase === "FillingCode"
                         || root.browser.autoPhase === "VerifyingSubmission"
                         || root.browser.autoPhase === "TriggeringSubmit"
                         || root.browser.autoPhase === "AwaitingConfirmation"
                         || root.browser.autoPhase === "WaitingForJudge"
                         || root.browser.autoPhase === "Judging")
                running: visible
                implicitWidth: 16
                implicitHeight: 16
            }

            Text {
                Layout.fillWidth: true
                text: root.browser
                      ? "记录：" + (root.browser.recordId.length > 0
                                    ? "R" + root.browser.recordId : "—")
                      : "记录：—"
                color: root.browser && root.browser.recordId.length > 0
                       ? Theme.accent : Theme.textMuted
                font.pixelSize: 10
                elide: Text.ElideRight
            }
        }

        Text {
            Layout.fillWidth: true
            visible: root.browser && root.browser.recordId.length > 0
            text: root.browser
                  ? "状态：" + (root.browser.judgeStatus || "—")
                    + "   得分：" + (root.browser.scoreText || "—")
                    + "   时间：" + (root.browser.timeText ? root.browser.timeText + " ms" : "—")
                    + "   内存：" + (root.browser.memoryText || "—")
                  : ""
            color: root.statusColor()
            font.pixelSize: 10
            wrapMode: Text.Wrap
        }

        Text {
            Layout.fillWidth: true
            visible: root.browser && root.browser.recordId.length > 0
            text: root.browser
                  ? "语言：" + (root.browser.languageText || "—")
                    + "   测试点：" + (root.browser.pointsText || "—")
                    + (root.browser.codeLengthText.length > 0
                       ? "   代码：" + root.browser.codeLengthText : "")
                  : ""
            color: Theme.textMuted
            font.pixelSize: 10
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Item { Layout.fillWidth: true }
            ActionButton {
                visible: root.browser && root.browser.autoActive
                         && !root.browser.autoSubmitTriggered
                text: "取消"
                compact: true
                danger: true
                onClicked: {
                    root.browser.cancelAuto()
                    root.dismissed = true
                }
            }
            ActionButton {
                visible: root.browser && (root.browser.autoPhase === "Finished"
                         || root.browser.autoPhase === "SubmissionUnconfirmed"
                         || root.browser.autoPhase === "Failed"
                         || root.browser.autoPhase === "Cancelled")
                text: "隐藏"
                compact: true
                onClicked: {
                    root.dismissed = true
                    root.browser.dismissAutoCard()
                }
            }
        }
    }
}
