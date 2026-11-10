import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0

// Right-hand authentication panel.  Only the form area changes between login
// and registration; the K logo, particles and right background stay alive.
Item {
    id: root

    property real revealProgress: 0
    property bool successAnimating: false
    property bool registerMode: false
    property bool credentialsApplied: false
    property string loginError: ""
    property string registerError: ""
    property string loginNotice: ""
    property bool showLoginPassword: false
    property bool showRegisterPassword: false
    property bool showRegisterConfirm: false
    // Set synchronously on the first press so the button feedback does not
    // depend on the network/controller event round-trip.
    property bool loginSubmitting: false

    readonly property bool busy: KideAccount.busy || root.loginSubmitting
    readonly property real splitX: width * 0.40
    readonly property real formWidth: Math.min(400, Math.max(300, width * 0.60 - 96))

    signal loginRequested(string username, string password)
    signal registrationRequested(string username, string email, string password)
    signal continueSessionRequested()
    signal watercolorFinished()

    function applyCredentials() {
        if (!KideAccount.credentialsLoaded || credentialsApplied)
            return
        loginUsername.text = KideAccount.username
        loginPassword.text = ""
        credentialsApplied = true
    }

    function showError(message) {
        loginSubmitting = false
        loginError = message
        registerError = ""
    }

    function showRegistrationError(message) {
        registerError = message
        loginError = ""
    }

    function showNotice(message) {
        loginSubmitting = false
        loginNotice = message
        loginError = ""
    }

    function registrationSucceeded(username) {
        loginSubmitting = false
        registerMode = false
        loginUsername.text = username
        loginPassword.text = ""
        loginError = ""
        registerError = ""
        loginNotice = "账号创建成功，请登录 KIDE。"
        Qt.callLater(function() { loginPassword.forceActiveFocus() })
    }

    function playSuccessWatercolor(seed) {
        if (successAnimating)
            return
        loginSubmitting = false
        successAnimating = true
        formArea.enabled = false
        loginError = ""
        registerError = ""
        successWatercolor.visible = true
        successWatercolor.play(seed)
    }

    function submitLogin() {
        if (busy || successAnimating)
            return
        loginNotice = ""
        loginError = ""
        if (loginUsername.text.length === 0) {
            loginError = "请输入用户名。"
            loginUsername.forceActiveFocus()
            return
        }
        if (!KideAccount.validateUsername(loginUsername.text)) {
            loginError = "用户名必须是 3–32 位 ASCII 字符，首字符为字母或数字。"
            loginUsername.forceActiveFocus()
            return
        }
        if (loginPassword.text.length === 0) {
            loginError = "请输入密码。"
            loginPassword.forceActiveFocus()
            return
        }
        // Show "正在登录…" and lock the form immediately, before the
        // asynchronous controller/network work begins.  The controller's
        // success/failure signal clears this state.
        loginSubmitting = true
        loginRequested(loginUsername.text, loginPassword.text)
    }

    function submitRegistration() {
        if (busy || successAnimating)
            return
        registerError = ""
        loginError = ""
        if (registerUsername.text.length === 0) {
            registerError = "请输入用户名。"
            registerUsername.forceActiveFocus()
            return
        }
        if (!KideAccount.validateUsername(registerUsername.text)) {
            registerError = "用户名必须是 3–32 位 ASCII 字符，首字符为字母或数字。"
            registerUsername.forceActiveFocus()
            return
        }
        if (registerEmail.text.trim().length === 0) {
            registerError = "请输入电子邮箱。"
            registerEmail.forceActiveFocus()
            return
        }
        if (!KideAccount.validateEmail(registerEmail.text)) {
            registerError = "电子邮箱格式不正确。"
            registerEmail.forceActiveFocus()
            return
        }
        if (!KideAccount.validatePassword(registerPassword.text)) {
            registerError = "密码长度必须为 8–128 个 UTF-8 字节。"
            registerPassword.forceActiveFocus()
            return
        }
        if (registerPassword.text !== registerConfirm.text) {
            registerError = "两次输入的密码不一致。"
            registerConfirm.forceActiveFocus()
            return
        }
        registrationRequested(registerUsername.text, registerEmail.text.trim(),
                              registerPassword.text)
    }

    function openRegister() {
        if (busy || successAnimating)
            return
        registerError = ""
        loginError = ""
        loginNotice = ""
        registerMode = true
        registerUsername.text = loginUsername.text
        registerEmail.text = ""
        registerPassword.text = ""
        registerConfirm.text = ""
        Qt.callLater(function() {
            if (registerUsername.text.length === 0)
                registerUsername.forceActiveFocus()
            else
                registerEmail.forceActiveFocus()
        })
    }

    function backToLogin() {
        if (busy || successAnimating)
            return
        registerMode = false
        registerError = ""
        loginError = ""
        Qt.callLater(function() {
            if (loginPassword.text.length > 0)
                loginButton.forceActiveFocus()
            else
                loginPassword.forceActiveFocus()
        })
    }

    Connections {
        target: KideAccount
        function onCredentialsLoadedChanged() { root.applyCredentials() }
        function onUsernameChanged() {
            if (!root.credentialsApplied && KideAccount.credentialsLoaded)
                root.applyCredentials()
        }
        function onBusyChanged() {
            if (!KideAccount.busy)
                root.loginSubmitting = false
        }
    }

    Component.onCompleted: applyCredentials()

    onVisibleChanged: {
        if (visible) {
            Qt.callLater(function() {
                if (root.registerMode)
                    registerUsername.forceActiveFocus()
                else if (loginUsername.text.length === 0)
                    loginUsername.forceActiveFocus()
                else
                    loginPassword.forceActiveFocus()
            })
        }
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
        visible: true
        onFinished: {
            root.successAnimating = false
            root.watercolorFinished()
        }
    }

    Item {
        id: formArea
        width: root.formWidth
        height: Math.max(loginColumn.implicitHeight, registerColumn.implicitHeight)
        x: rightPanel.x + (rightPanel.width - width) / 2
        y: (root.height - height) / 2 + (1 - root.revealProgress) * 18
        opacity: root.revealProgress
        enabled: !root.successAnimating

        Item {
            id: loginForm
            width: parent.width
            height: loginColumn.implicitHeight
            opacity: root.registerMode ? 0 : 1
            x: root.registerMode ? -16 : 0
            visible: opacity > 0.001
            enabled: !root.registerMode && !root.busy

            Behavior on opacity {
                NumberAnimation { duration: 260; easing.type: Easing.InOutCubic }
            }
            Behavior on x {
                NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
            }

            Column {
                id: loginColumn
                width: parent.width
                spacing: 9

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
                    id: loginUsername
                    width: parent.width
                    height: 44
                    placeholderText: "请输入用户名"
                    color: Theme.textPrimary
                    placeholderTextColor: Theme.textMuted
                    font.pixelSize: 15
                    selectByMouse: true
                    focusPolicy: Qt.StrongFocus
                    KeyNavigation.tab: loginPassword
                    KeyNavigation.backtab: loginButton
                    background: Rectangle {
                        color: Theme.background
                        radius: Theme.radiusSmall
                        border.width: 1
                        border.color: loginUsername.activeFocus ? Theme.accent : Theme.border
                    }
                    onTextChanged: { root.loginError = ""; root.loginNotice = "" }
                    onAccepted: loginPassword.forceActiveFocus()
                }

                Text {
                    text: "密码"
                    color: Theme.textSecondary
                    font.pixelSize: 12
                    topPadding: 3
                }

                Item {
                    width: parent.width
                    height: 44
                    TextField {
                        id: loginPassword
                        width: parent.width
                        height: 44
                        rightPadding: 48
                        placeholderText: "请输入密码"
                        color: Theme.textPrimary
                        placeholderTextColor: Theme.textMuted
                        font.pixelSize: 15
                        echoMode: root.showLoginPassword ? TextInput.Normal : TextInput.Password
                        selectByMouse: true
                        focusPolicy: Qt.StrongFocus
                        KeyNavigation.tab: loginButton
                        KeyNavigation.backtab: loginUsername
                        background: Rectangle {
                            color: Theme.background
                            radius: Theme.radiusSmall
                            border.width: 1
                            border.color: loginPassword.activeFocus ? Theme.accent : Theme.border
                        }
                        onTextChanged: { root.loginError = ""; root.loginNotice = "" }
                        onAccepted: root.submitLogin()
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.showLoginPassword ? "隐藏" : "显示"
                        color: Theme.accent
                        font.pixelSize: 11
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.showLoginPassword = !root.showLoginPassword
                        }
                    }
                }

                Text {
                    width: parent.width
                    text: root.loginNotice
                    visible: text.length > 0
                    color: Theme.accent
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }

                Text {
                    id: loginErrorText
                    width: parent.width
                    text: root.loginError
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
                    enabled: !root.busy && !root.successAnimating
                    KeyNavigation.tab: registerLinkButton
                    KeyNavigation.backtab: loginPassword
                    Accessible.role: Accessible.Button
                    Accessible.name: "登录 KIDE"

                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: !loginButton.enabled ? "#AEB6C3"
                               : (loginButton.down ? "#D5DCE8"
                                 : (loginButton.hovered ? "#F4F7FB" : "#E6EAF0"))
                    }

                    contentItem: Text {
                        text: root.busy ? "正在登录…" : "登录"
                        color: "#15181E"
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    // Start on press so a single physical click is never lost
                    // while the button/network state is changing.
                    onPressed: root.submitLogin()
                    onClicked: root.submitLogin()
                }

                AbstractButton {
                    width: parent.width
                    height: 32
                    visible: KideAccount.sessionAvailable && !root.registerMode
                    enabled: !root.busy
                    Accessible.role: Accessible.Button
                    Accessible.name: "继续使用上次账号"
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }
                    contentItem: Text {
                        text: root.busy ? "正在验证会话…"
                                        : ("继续使用上次账号  @" + KideAccount.sessionUsername)
                        color: Theme.accent
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    onClicked: root.continueSessionRequested()
                }

                AbstractButton {
                    id: registerLinkButton
                    width: parent.width
                    height: 26
                    focusPolicy: Qt.StrongFocus
                    KeyNavigation.tab: loginUsername
                    KeyNavigation.backtab: loginButton
                    hoverEnabled: true
                    Accessible.role: Accessible.Button
                    Accessible.name: "注册账号"
                    background: Item {}
                    contentItem: Row {
                        anchors.centerIn: parent
                        spacing: 4
                        Text {
                            text: "还没有账号？"
                            color: Theme.textMuted
                            font.pixelSize: 12
                        }
                        Text {
                            text: "注册账号"
                            color: Theme.accent
                            font.pixelSize: 12
                        }
                    }
                    onClicked: root.openRegister()
                }

                Text {
                    width: parent.width
                    text: "通过 KIDE 安全账号服务登录"
                    color: Theme.textMuted
                    font.pixelSize: 10
                    horizontalAlignment: Text.AlignHCenter
                    topPadding: 4
                }
            }
        }

        Item {
            id: registerForm
            width: parent.width
            height: registerColumn.implicitHeight
            opacity: root.registerMode ? 1 : 0
            x: root.registerMode ? 0 : 16
            visible: opacity > 0.001
            enabled: root.registerMode && !root.busy

            Behavior on opacity {
                NumberAnimation { duration: 260; easing.type: Easing.InOutCubic }
            }
            Behavior on x {
                NumberAnimation { duration: 260; easing.type: Easing.OutCubic }
            }

            Column {
                id: registerColumn
                width: parent.width
                spacing: 8

                Text {
                    width: parent.width
                    text: "创建 KIDE 账号"
                    color: Theme.textPrimary
                    font.pixelSize: 28
                    font.weight: Font.DemiBold
                }

                Text {
                    width: parent.width
                    text: "开启你的编程之旅"
                    color: Theme.textMuted
                    font.pixelSize: 13
                    bottomPadding: 10
                }

                Text { text: "用户名"; color: Theme.textSecondary; font.pixelSize: 12 }
                TextField {
                    id: registerUsername
                    width: parent.width
                    height: 42
                    placeholderText: "3–32 位英文字母、数字、._-"
                    color: Theme.textPrimary
                    placeholderTextColor: Theme.textMuted
                    font.pixelSize: 14
                    selectByMouse: true
                    focusPolicy: Qt.StrongFocus
                    KeyNavigation.tab: registerEmail
                    background: Rectangle {
                        color: Theme.background; radius: Theme.radiusSmall; border.width: 1
                        border.color: registerUsername.activeFocus ? Theme.accent : Theme.border
                    }
                    onTextChanged: root.registerError = ""
                    onAccepted: registerEmail.forceActiveFocus()
                }

                Text { text: "电子邮箱"; color: Theme.textSecondary; font.pixelSize: 12; topPadding: 2 }
                TextField {
                    id: registerEmail
                    width: parent.width
                    height: 42
                    placeholderText: "name@example.com"
                    color: Theme.textPrimary
                    placeholderTextColor: Theme.textMuted
                    font.pixelSize: 14
                    selectByMouse: true
                    focusPolicy: Qt.StrongFocus
                    KeyNavigation.tab: registerPassword
                    background: Rectangle {
                        color: Theme.background; radius: Theme.radiusSmall; border.width: 1
                        border.color: registerEmail.activeFocus ? Theme.accent : Theme.border
                    }
                    onTextChanged: root.registerError = ""
                    onAccepted: registerPassword.forceActiveFocus()
                }

                Text { text: "密码"; color: Theme.textSecondary; font.pixelSize: 12; topPadding: 2 }
                Item {
                    width: parent.width
                    height: 42
                    TextField {
                        id: registerPassword
                        width: parent.width
                        height: 42
                        rightPadding: 48
                        placeholderText: "至少 8 个字符，建议 12 个以上"
                        color: Theme.textPrimary
                        placeholderTextColor: Theme.textMuted
                        font.pixelSize: 14
                        echoMode: root.showRegisterPassword ? TextInput.Normal : TextInput.Password
                        selectByMouse: true
                        focusPolicy: Qt.StrongFocus
                        KeyNavigation.tab: registerConfirm
                        background: Rectangle {
                            color: Theme.background; radius: Theme.radiusSmall; border.width: 1
                            border.color: registerPassword.activeFocus ? Theme.accent : Theme.border
                        }
                        onTextChanged: root.registerError = ""
                        onAccepted: registerConfirm.forceActiveFocus()
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.showRegisterPassword ? "隐藏" : "显示"
                        color: Theme.accent
                        font.pixelSize: 11
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.showRegisterPassword = !root.showRegisterPassword
                        }
                    }
                }

                Text { text: "确认密码"; color: Theme.textSecondary; font.pixelSize: 12; topPadding: 2 }
                Item {
                    width: parent.width
                    height: 42
                    TextField {
                        id: registerConfirm
                        width: parent.width
                        height: 42
                        rightPadding: 48
                        placeholderText: "再次输入密码"
                        color: Theme.textPrimary
                        placeholderTextColor: Theme.textMuted
                        font.pixelSize: 14
                        echoMode: root.showRegisterConfirm ? TextInput.Normal : TextInput.Password
                        selectByMouse: true
                        focusPolicy: Qt.StrongFocus
                        KeyNavigation.tab: registerButton
                        background: Rectangle {
                            color: Theme.background; radius: Theme.radiusSmall; border.width: 1
                            border.color: registerConfirm.activeFocus ? Theme.accent : Theme.border
                        }
                        onTextChanged: root.registerError = ""
                        onAccepted: root.submitRegistration()
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.showRegisterConfirm ? "隐藏" : "显示"
                        color: Theme.accent
                        font.pixelSize: 11
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.showRegisterConfirm = !root.showRegisterConfirm
                        }
                    }
                }

                Text {
                    text: "邮箱验证"
                    color: Theme.textSecondary
                    font.pixelSize: 12
                    topPadding: 2
                }
                Row {
                    width: parent.width
                    height: 38
                    spacing: 8
                    opacity: 0.55
                    TextField {
                        width: parent.width - 104
                        height: 38
                        enabled: false
                        placeholderText: "验证码功能即将开放"
                        color: Theme.textPrimary
                        placeholderTextColor: Theme.textMuted
                        font.pixelSize: 13
                        background: Rectangle {
                            color: Theme.background; radius: Theme.radiusSmall
                            border.width: 1; border.color: Theme.border
                        }
                    }
                    AbstractButton {
                        width: 96
                        height: 38
                        enabled: false
                        background: Rectangle {
                            radius: Theme.radiusSmall
                            color: Theme.background
                            border.width: 1
                            border.color: Theme.border
                        }
                        contentItem: Text {
                            text: "发送验证码"
                            color: Theme.textMuted
                            font.pixelSize: 11
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
                Text {
                    width: parent.width
                    text: "邮箱验证功能即将开放，当前注册无需验证码。"
                    color: Theme.textMuted
                    font.pixelSize: 10
                    wrapMode: Text.Wrap
                    bottomPadding: 2
                }

                Text {
                    id: registerErrorText
                    width: parent.width
                    text: root.registerError
                    visible: text.length > 0
                    color: Theme.error
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }

                AbstractButton {
                    id: registerButton
                    width: parent.width
                    height: 44
                    enabled: !root.busy
                    focusPolicy: Qt.StrongFocus
                    hoverEnabled: true
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: !registerButton.enabled ? "#AEB6C3"
                               : (registerButton.down ? "#D5DCE8"
                                 : (registerButton.hovered ? "#F4F7FB" : "#E6EAF0"))
                    }
                    contentItem: Text {
                        text: root.busy ? "正在创建账号…" : "创建账号"
                        color: "#15181E"
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: root.submitRegistration()
                }

                AbstractButton {
                    id: backToLoginButton
                    width: parent.width
                    height: 24
                    focusPolicy: Qt.StrongFocus
                    hoverEnabled: true
                    Accessible.role: Accessible.Button
                    Accessible.name: "返回登录"
                    background: Item {}
                    contentItem: Row {
                        anchors.centerIn: parent
                        spacing: 4
                        Text {
                            text: "已有账号？"
                            color: Theme.textMuted
                            font.pixelSize: 12
                        }
                        Text {
                            text: "返回登录"
                            color: Theme.accent
                            font.pixelSize: 12
                        }
                    }
                    onClicked: root.backToLogin()
                }
            }
        }
    }
    // Minimal login music control: compact volume slider + mute button.  It is
    // kept above the form but away from the main authentication actions.
    Slider {
        id: musicVolume
        width: 90
        height: 16
        anchors.right: musicToggle.left
        anchors.rightMargin: 8
        anchors.verticalCenter: musicToggle.verticalCenter
        z: 20
        visible: musicToggle.visible && KideLoginMusic.available
        enabled: KideLoginMusic.available
        from: 0
        to: 1
        value: KideLoginMusic.volume
        Accessible.name: "背景音乐音量"
        // Only a real drag changes the user preference.  This prevents value
        // initialization/layout from accidentally writing 1.0 to QSettings.
        onMoved: if (pressed) KideLoginMusic.volume = value

        background: Rectangle {
            x: musicVolume.leftPadding
            y: musicVolume.topPadding + musicVolume.availableHeight / 2 - height / 2
            width: musicVolume.availableWidth
            height: 3
            radius: 1.5
            color: "#D8DFE9"
            Rectangle {
                width: musicVolume.visualPosition * parent.width
                height: parent.height
                radius: 1.5
                color: KideLoginMusic.muted ? "#98A2B3" : "#2F6BFF"
            }
        }
        handle: Rectangle {
            x: musicVolume.leftPadding + musicVolume.visualPosition
               * (musicVolume.availableWidth - width)
            y: musicVolume.topPadding + musicVolume.availableHeight / 2 - height / 2
            width: 10
            height: 10
            radius: 5
            color: "#FFFFFF"
            border.width: 1
            border.color: KideLoginMusic.muted ? "#98A2B3" : "#2F6BFF"
        }
        ToolTip.visible: hovered
        ToolTip.text: "背景音乐音量 " + Math.round(value * 100) + "%"
    }

    AbstractButton {
        id: musicToggle
        width: 32
        height: 32
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 20
        anchors.bottomMargin: 20
        z: 20
        visible: root.revealProgress > 0.25 && !root.successAnimating
        enabled: KideLoginMusic.available
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: KideLoginMusic.muted ? "背景音乐已静音，点击恢复" : "关闭背景音乐"
        onClicked: KideLoginMusic.toggleMuted()

        background: Rectangle {
            radius: 16
            color: musicToggle.hovered ? "#EEF3F9" : "#F7F9FC"
            border.width: 1
            border.color: musicToggle.hovered ? "#B9C5D6" : "#D8DFE9"
        }

        contentItem: Item {
            Text {
                anchors.centerIn: parent
                text: "♪"
                color: KideLoginMusic.muted ? "#98A2B3" : "#2F6BFF"
                font.pixelSize: 17
            }
            Rectangle {
                visible: KideLoginMusic.muted
                anchors.centerIn: parent
                width: 20
                height: 2
                radius: 1
                rotation: -45
                color: "#D9534F"
            }
        }

        ToolTip.visible: hovered
        ToolTip.text: KideLoginMusic.muted
                     ? "背景音乐：已静音（点击恢复）"
                     : "背景音乐：开启（点击静音）"
    }
}
