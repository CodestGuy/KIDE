import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0

// A real top-level Qt Quick window.  It intentionally coexists with the native
// WebView2 HWNDs instead of being a QML popup inside the ProblemSheet scene.
Window {
    id: root

    property var browser
    property Window ownerWindow
    property bool busy: false
    property string errorText: ""
    property string pendingImage: ""

    width: 380
    height: 328
    color: "transparent"
    flags: Qt.Dialog | Qt.FramelessWindowHint
    modality: Qt.WindowModal
    transientParent: ownerWindow
    title: "洛谷安全验证"
    visible: false

    function centerOnOwner() {
        if (!ownerWindow) {
            x = Math.round((Screen.width - width) / 2)
            y = Math.round((Screen.height - height) / 2)
            return
        }
        const px = ownerWindow.x + Math.round((ownerWindow.width - width) / 2)
        const py = ownerWindow.y + Math.round((ownerWindow.height - height) / 2)
        x = Math.max(0, Math.min(px, Screen.desktopAvailableWidth - width))
        y = Math.max(0, Math.min(py, Screen.desktopAvailableHeight - height))
    }

    function presentWithImage(dataUrl) {
        verifyWatchdog.stop()
        pendingImage = dataUrl
        if (!CaptchaController.setImageData(dataUrl)) {
            errorText = "验证码图片解码失败，请点击刷新重试。"
            busy = false
        } else {
            errorText = ""
        }
        input.text = ""
        busy = false
        centerOnOwner()
        visible = true
        raise()
        requestActivate()
        input.forceActiveFocus()
    }

    function showError(message) {
        verifyWatchdog.stop()
        busy = false
        errorText = message
        input.text = ""
        if (visible)
            input.forceActiveFocus()
    }

    function handleVerifyTimeout() {
        if (!busy || !visible)
            return
        busy = false
        input.text = ""
        errorText = "验证码验证超时，请重新输入，或关闭后重新提交。"
        CaptchaController.markError(errorText)
        if (browser)
            browser.failCaptchaVerification(errorText)
        input.forceActiveFocus()
    }

    function confirm() {
        if (busy || input.text.trim().length === 0)
            return
        if (!browser || !browser.captchaActive) {
            busy = false
            errorText = "当前验证码任务已失效，请取消后重新发起提交。"
            return
        }
        busy = true
        errorText = ""
        CaptchaController.markVerifying()
        verifyWatchdog.restart()
        browser.submitCaptchaAnswer(input.text.trim())
    }

    function refresh() {
        if (busy)
            return
        if (!browser || !browser.captchaActive) {
            errorText = "当前验证码任务已失效，请取消后重新发起提交。"
            return
        }
        busy = true
        errorText = ""
        input.text = ""
        verifyWatchdog.stop()
        CaptchaController.markLoading()
        browser.refreshCaptcha()
    }

    function finish() {
        verifyWatchdog.stop()
        busy = false
        CaptchaController.clear()
        pendingImage = ""
        errorText = ""
        input.text = ""
        visible = false
    }

    function cancel() {
        if (!visible)
            return
        if (browser)
            browser.cancelCaptcha(true)
        finish()
    }

    onVisibleChanged: {
        if (visible) {
            input.forceActiveFocus()
            input.cursorPosition = input.text.length
        }
    }

    onClosing: function(close) {
        if (browser)
            browser.cancelCaptcha(browser.captchaActive === true)
        finish()
    }

    Shortcut {
        sequence: "Escape"
        enabled: root.visible
        onActivated: root.cancel()
    }

    Rectangle {
        id: card
        anchors.fill: parent
        radius: 14
        color: Theme.surface
        border.width: 1
        border.color: Theme.borderStrong

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    width: 7
                    height: 7
                    radius: 3.5
                    color: Theme.warning
                }
                Text {
                    text: "洛谷安全验证"
                    color: Theme.textPrimary
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                Item { Layout.fillWidth: true }
                AbstractButton {
                    width: 24
                    height: 24
                    onClicked: root.cancel()
                    background: null
                    contentItem: Text {
                        text: "×"
                        color: closeHover.hovered ? Theme.textPrimary : Theme.textSecondary
                        font.pixelSize: 18
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    HoverHandler {
                        id: closeHover
                        cursorShape: Qt.PointingHandCursor
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: "请填写图片中的验证码"
                color: Theme.textSecondary
                font.pixelSize: 11
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 82
                radius: 8
                color: Theme.editorBackground
                border.width: 1
                border.color: Theme.border

                Image {
                    anchors.fill: parent
                    anchors.margins: 8
                    source: CaptchaController.imageSource
                    cache: false
                    asynchronous: true
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                Text {
                    anchors.centerIn: parent
                    visible: !CaptchaController.hasImage
                    text: "正在获取验证码图片…"
                    color: Theme.textMuted
                    font.pixelSize: 11
                }
            }

            TextField {
                id: input
                Layout.fillWidth: true
                Layout.preferredHeight: 38
                placeholderText: "请输入验证码"
                color: Theme.textPrimary
                placeholderTextColor: Theme.textMuted
                font.pixelSize: 13
                selectByMouse: true
                enabled: !root.busy
                focus: true
                onAccepted: root.confirm()

                background: Rectangle {
                    radius: 8
                    color: Theme.editorBackground
                    border.width: 1
                    border.color: input.activeFocus ? Theme.accent : Theme.border
                }
            }

            Text {
                Layout.fillWidth: true
                text: root.errorText
                visible: root.errorText.length > 0
                color: Theme.error
                font.pixelSize: 10
                wrapMode: Text.Wrap
                elide: Text.ElideRight
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                AbstractButton {
                    enabled: !root.busy
                    onClicked: root.refresh()
                    background: null
                    contentItem: Text {
                        text: "刷新验证码"
                        color: refreshHover.hovered && parent.enabled
                               ? Theme.textPrimary : Theme.textSecondary
                        font.pixelSize: 11
                    }
                    HoverHandler {
                        id: refreshHover
                        cursorShape: Qt.PointingHandCursor
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: cancelButton
                    text: "关闭"
                    onClicked: root.cancel()
                    implicitHeight: 34
                    implicitWidth: 64

                    contentItem: Text {
                        text: cancelButton.text
                        color: cancelButton.hovered ? Theme.textPrimary : Theme.textSecondary
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 8
                        color: cancelButton.down ? Theme.buttonPressed : "transparent"
                        border.width: 1
                        border.color: cancelButton.hovered ? Theme.borderStrong : Theme.border
                    }
                }

                Button {
                    id: confirmButton
                    text: root.busy ? "验证中…" : "确认"
                    enabled: !root.busy && input.text.trim().length > 0
                    onClicked: root.confirm()
                    implicitHeight: 34
                    implicitWidth: 90

                    contentItem: Text {
                        text: confirmButton.text
                        color: confirmButton.enabled ? "#0E1520" : Theme.textMuted
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 8
                        color: confirmButton.enabled
                               ? (confirmButton.down ? Qt.darker(Theme.accent, 1.15)
                                                     : Theme.accent)
                               : Theme.buttonHover
                    }
                }
            }
        }
    }

    Timer {
        id: verifyWatchdog
        interval: 8000
        repeat: false
        onTriggered: root.handleVerifyTimeout()
    }

    Connections {
        target: root.browser

        function onCaptchaImageReady(dataUrl) {
            root.presentWithImage(dataUrl)
        }

        function onCaptchaVerifyFailed(message) {
            root.showError(message)
            if (browser)
                browser.resyncCaptchaImage()
            input.forceActiveFocus()
        }

        function onCaptchaVerified() {
            root.finish()
        }
    }
}
