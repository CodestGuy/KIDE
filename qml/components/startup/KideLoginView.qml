import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

// Right-hand local login panel.  The left 40% stays transparent so the
// completed K rendered by KideStartupOverlay remains visible underneath.
Item {
    id: root

    property real revealProgress: 0
    property bool successAnimating: false
    signal loginRequested(string username, string password)
    signal watercolorFinished()

    readonly property real splitX: width * 0.40
    readonly property real formWidth: Math.min(380, Math.max(280, width * 0.60 - 96))

    function applyCredentials() {
        if (!KideAccount.credentialsLoaded || credentialsApplied)
            return
        usernameField.text = KideAccount.username
        passwordField.text = KideAccount.password
        credentialsApplied = true
    }

    function showError(message) {
        errorText.text = message
    }

    function playSuccessWatercolor(seed) {
        if (successAnimating)
            return
        successAnimating = true
        form.enabled = false
        errorText.text = ""
        successWatercolor.visible = true
        successWatercolor.play(seed)
    }

    function submit() {
        errorText.text = ""
        if (usernameField.text.length === 0) {
            errorText.text = "请输入用户名"
            usernameField.forceActiveFocus()
            return
        }
        if (passwordField.text.length === 0) {
            errorText.text = "请输入密码"
            passwordField.forceActiveFocus()
            return
        }
        if (!/^[!-~]+$/.test(usernameField.text)
                || !/^[!-~]+$/.test(passwordField.text)) {
            errorText.text = "用户名或密码包含不支持的字符"
            return
        }
        loginRequested(usernameField.text, passwordField.text)
    }

    property bool credentialsApplied: false

    Connections {
        target: KideAccount
        function onCredentialsLoadedChanged() { root.applyCredentials() }
    }

    Component.onCompleted: applyCredentials()

    onVisibleChanged: {
        if (visible)
            Qt.callLater(function() { usernameField.forceActiveFocus() })
    }

    Rectangle {
        id: rightPanel
        x: root.splitX
        width: root.width - root.splitX
        height: root.height
        color: Theme.chrome
        opacity: Math.min(1, root.revealProgress * 1.2)

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: 1
            color: Theme.borderStrong
        }
    }

    KideLoginSuccessWatercolor {
        id: successWatercolor
        x: rightPanel.x
        y: 0
        width: rightPanel.width
        height: root.height
        // Keep the shader effects warmed up at progress 0 (fully transparent)
        // while the user is on the login page.  The first visible frame of the
        // watercolor then reveals immediately instead of waiting for shader
        // compilation/texture upload after the click.
        visible: true
        onFinished: {
            root.successAnimating = false
            root.watercolorFinished()
        }
    }

    Item {
        id: form
        width: root.formWidth
        height: formColumn.implicitHeight
        x: rightPanel.x + (rightPanel.width - width) / 2
        y: (root.height - height) / 2 + (1 - root.revealProgress) * 18
        opacity: root.revealProgress

        Column {
            id: formColumn
            width: parent.width
            spacing: 10

            Text {
                width: parent.width
                text: "欢迎使用 KIDE"
                color: Theme.textPrimary
                font.pixelSize: 28
                font.weight: Font.DemiBold
            }

            Text {
                width: parent.width
                text: "登录以继续"
                color: Theme.textMuted
                font.pixelSize: 13
                bottomPadding: 12
            }

            Text {
                text: "用户名"
                color: Theme.textSecondary
                font.pixelSize: 12
            }

            TextField {
                id: usernameField
                width: parent.width
                height: 44
                placeholderText: "请输入用户名"
                color: Theme.textPrimary
                placeholderTextColor: Theme.textMuted
                font.pixelSize: 15
                selectByMouse: true
                focusPolicy: Qt.StrongFocus
                KeyNavigation.tab: passwordField
                KeyNavigation.backtab: loginButton
                validator: RegularExpressionValidator {
                    regularExpression: /^[!-~]*$/
                }
                background: Rectangle {
                    color: Theme.background
                    radius: Theme.radiusSmall
                    border.width: 1
                    border.color: usernameField.activeFocus
                                  ? Theme.accent : Theme.border
                }
                onTextChanged: root.showError("")
                onAccepted: passwordField.forceActiveFocus()
            }

            Text {
                text: "密码"
                color: Theme.textSecondary
                font.pixelSize: 12
                topPadding: 4
            }

            TextField {
                id: passwordField
                width: parent.width
                height: 44
                placeholderText: "请输入密码"
                color: Theme.textPrimary
                placeholderTextColor: Theme.textMuted
                font.pixelSize: 15
                echoMode: TextInput.Password
                selectByMouse: true
                focusPolicy: Qt.StrongFocus
                KeyNavigation.tab: loginButton
                KeyNavigation.backtab: usernameField
                validator: RegularExpressionValidator {
                    regularExpression: /^[!-~]*$/
                }
                background: Rectangle {
                    color: Theme.background
                    radius: Theme.radiusSmall
                    border.width: 1
                    border.color: passwordField.activeFocus
                                  ? Theme.accent : Theme.border
                }
                onTextChanged: root.showError("")
                onAccepted: root.submit()
            }

            Text {
                id: errorText
                width: parent.width
                text: ""
                visible: text.length > 0
                color: Theme.error
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }

            AbstractButton {
                id: loginButton
                width: parent.width
                height: 46
                focusPolicy: Qt.StrongFocus
                hoverEnabled: true
                KeyNavigation.tab: usernameField
                KeyNavigation.backtab: passwordField
                Accessible.role: Accessible.Button
                Accessible.name: "登录 KIDE 本地账号"

                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: loginButton.down
                           ? "#D5DCE8"
                           : (loginButton.hovered ? "#F4F7FB" : "#E6EAF0")
                }

                contentItem: Text {
                    text: "登录"
                    color: "#15181E"
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: root.submit()
            }

            Text {
                width: parent.width
                topPadding: 8
                text: "本地演示模式 · 暂无服务器验证"
                color: Theme.textMuted
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
