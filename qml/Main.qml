import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import KIDE 1.0
import KIDE.Backend 1.0

ApplicationWindow {
    id: window

    width: 1280
    height: 800
    minimumWidth: 900
    minimumHeight: 600
    // Open at the same size as the window's title-bar maximize button.  The
    // startup overlay and its Canvas fill the maximized client area.
    visibility: Window.Maximized
    visible: true
    color: Theme.background
    title: "KIDE — " + App.documentFileName + (App.documentModified ? " *" : "")

    property bool forceClose: false
    property bool nativeModalActive: false
    // Only the supplied LightScan package is available.  The constant keeps the
    // splash swappable without touching the main-window flow.
    readonly property string startupAnimationStyle: "light-scan"

    onWidthChanged: problemSheet.scheduleNativeRefresh()
    onHeightChanged: problemSheet.scheduleNativeRefresh()

    function replayStartupAnimation() {
        if (startupAnimationStyle !== "light-scan")
            return
        startupSplashLoader.active = false
        Qt.callLater(function() { startupSplashLoader.active = true })
    }

    function restoreEditorFocus() {
        // Hidden native WebView2 surfaces can retain Win32 focus even when
        // their QML item is no longer focused.  Release that focus first.
        if (luoguBrowserDialog.autoHidden)
            luoguBrowserDialog.releaseNativeFocus()
        if (problemSheet.minimized)
            problemSheet.releaseNativeFocus()
        if (!window.visible)
            window.show()
        window.requestActivate()
        Qt.callLater(function() { editorPane.forceEditorFocus() })
    }

    Connections {
        target: luoguBrowserDialog
        function onAutoHiddenChanged() {
            if (luoguBrowserDialog.autoHidden)
                window.restoreEditorFocus()
        }
        function onOpenedChanged() {
            if (!luoguBrowserDialog.opened)
                window.restoreEditorFocus()
        }
        function onAcceptedSubmission(oj, problemId, recordId, difficulty, kideUsername) {
            // The dialog has already checked this is a terminal Accepted result
            // for the current KIDE account.  The controller rechecks auth and
            // persists/uploads asynchronously; it never touches the UI thread.
            KideAccount.recordAcceptedProblem(oj, problemId, recordId,
                                               difficulty, kideUsername)
        }
    }

    Connections {
        target: problemSheet
        function onMinimizedChanged() {
            if (problemSheet.minimized)
                window.restoreEditorFocus()
        }
    }

    // The window can become active before the QML editor has received focus
    // (notably when launched through a file association).  Restore editor focus
    // only when no QML item owns focus, so explicit focus in the console or a
    // dialog is never stolen.
    onActiveChanged: {
        if (active)
            Qt.callLater(function() {
                if (window.active && !window.activeFocusItem)
                    editorPane.forceEditorFocus()
            })
    }
    onActiveFocusItemChanged: {
        if (window.active && !window.activeFocusItem)
            Qt.callLater(function() {
                if (window.active && !window.activeFocusItem)
                    editorPane.forceEditorFocus()
            })
    }

    onClosing: function(close) {
        if (window.forceClose)
            return
        close.accepted = false
        if (App.requestClose()) {
            window.forceClose = true
            window.close()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        TopBar {
            id: topBar
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.topBarHeight
        }

        Item {
            id: workspace
            Layout.fillWidth: true
            Layout.fillHeight: true

            SplitView {
                id: splitView
                anchors.fill: parent
                orientation: Qt.Vertical

                handle: Rectangle {
                    implicitHeight: 5
                    color: Theme.background

                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width
                        height: 1
                        color: SplitHandle.hovered ? Theme.accent : Theme.border

                        Behavior on color {
                            ColorAnimation { duration: Theme.durationFast }
                        }
                    }
                }

                EditorPane {
                    id: editorPane
                    SplitView.fillHeight: true
                    SplitView.minimumHeight: 240
                }

                ConsolePanel {
                    id: consolePanel
                    SplitView.preferredHeight: 230
                    SplitView.minimumHeight: 150
                }
            }

            ProblemSheet {
                id: problemSheet
                anchors.fill: parent
                z: 50
                visible: !window.nativeModalActive && !luoguBrowserDialog.pageVisible
                // The auth menu is now an in-window QML popup.  Hide only the
                // native problem WebView2 child while it is open, so no native
                // HWND can cover the menu or steal its first click.
                nativeSuspended: topBar.authMenuOpen
                onSubmitRequested: {
                    if (!OJ.loggedIn) {
                        OJ.beginLogin()
                    } else {
                        luoguBrowserDialog.startAutoSubmission(
                            OJ.problemId, App.currentSource(), OJ.problemTitle)
                    }
                }
            }

            RemoteJudgePanel {
                id: remoteJudgePanel
                browser: luoguBrowserDialog
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: 14
                anchors.rightMargin: 16
            }
        }

        StatusBar {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.statusBarHeight
            cursorLine: editorPane.cursorLine
            cursorColumn: editorPane.cursorColumn
        }
    }

    // Top-level overlay, not an independent startup window.  Loader removal
    // releases the Canvas and its two PNG textures after the fade completes.
    Loader {
        id: startupSplashLoader
        anchors.fill: parent
        z: 9999
        active: window.startupAnimationStyle === "light-scan"
        sourceComponent: KideStartupOverlay {
            anchors.fill: parent
            onFinished: {
                startupSplashLoader.active = false
                Qt.callLater(window.restoreEditorFocus)
            }
        }
    }

    Connections {
        target: KideAccount
        function onLogoutFinished(serverRevoked, message) {
            // Reuse the existing in-window login overlay.  The K/particle
            // objects are recreated only when the user explicitly logs out;
            // login/registration switching never recreates them.
            if (!startupSplashLoader.active)
                startupSplashLoader.active = true
            toast.show(message, !serverRevoked)
        }
    }

    Toast {
        id: toast
        z: 10000
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 18
        anchors.bottomMargin: Theme.statusBarHeight + 14
    }

    ConfirmDialog {
        id: confirmDialog
        onClosed: window.nativeModalActive = false
        onSaveRequested: App.resolveUnsavedChanges(0)
        onDiscardRequested: App.resolveUnsavedChanges(1)
        onCancelRequested: App.resolveUnsavedChanges(2)
    }

    OJAccessDialog {
        id: ojAccessDialog
        onClosed: window.nativeModalActive = false
        onBrowseRequested: problemSheet.openSheet()
        onLoginRequested: problemSheet.openSheet()
    }

    OJLogoutConfirmDialog {
        id: ojLogoutConfirmDialog
        onContinueRequested: {
            window.nativeModalActive = false
            luoguBrowserDialog.startLogout()
        }
        onCancelRequested: {
            window.nativeModalActive = false
            OJ.cancelLogout()
        }
    }

    LuoguBrowserDialog {
        id: luoguBrowserDialog
    }

    LuoguCaptchaDialog {
        id: luoguCaptchaDialog
        browser: luoguBrowserDialog
        ownerWindow: window
    }

    FileDialog {
        id: openDialog
        title: "打开 C++ 源文件"
        fileMode: FileDialog.OpenFile
        nameFilters: [
            "C++ 源文件 (*.cpp *.cc *.cxx *.h *.hpp)",
            "所有文件 (*.*)"
        ]
        onAccepted: App.openDocument(selectedFile)
        onRejected: App.cancelPendingAction()
    }

    FileDialog {
        id: saveDialog
        title: "保存 C++ 源文件"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "cpp"
        nameFilters: [
            "C++ 源文件 (*.cpp)",
            "所有文件 (*.*)"
        ]
        onAccepted: App.saveDocumentAt(selectedFile)
        onRejected: App.cancelPendingAction()
    }

    FileDialog {
        id: compilerDialog
        title: "选择 g++.exe"
        fileMode: FileDialog.OpenFile
        nameFilters: [
            "可执行文件 (*.exe)",
            "所有文件 (*.*)"
        ]
        onAccepted: App.setCompilerPath(selectedFile)
    }

    Connections {
        target: App

        function onContentReplaced(text) {
            editorPane.replaceText(text)
            if (App.currentFilePath === "")
                editorPane.placeCursorInMainBody()
            editorPane.forceEditorFocus()
        }

        function onUnsavedChangesRequested(label) {
            // The problem sheet hosts a native WebView2 child HWND.  Hide the
            // sheet while a QML modal dialog is open, otherwise the native
            // child can cover the save prompt and make the IDE unclosable.
            window.nativeModalActive = true
            confirmDialog.actionLabel = label
            confirmDialog.open()
        }

        function onOpenFileDialogRequested() {
            openDialog.currentFolder = App.openDialogFolder
            openDialog.open()
        }

        function onSaveFileDialogRequested() {
            // Start from a writable folder and pre-fill a sensible file name.
            // This avoids the native dialog defaulting to a protected system
            // directory (for example System32) when the app is launched from
            // certain shortcuts.
            saveDialog.currentFolder = App.saveDialogFolder
            saveDialog.selectedFile = App.saveDialogFile
            saveDialog.open()
        }

        function onCloseApproved() {
            window.forceClose = true
            window.close()
        }

        function onCompilerDialogRequested() {
            compilerDialog.open()
        }

        function onNotificationRequested(message, isError) {
            toast.show(message, isError)
        }
    }

    Connections {
        target: OJ

        function onAccessDialogRequested() {
            window.nativeModalActive = true
            ojAccessDialog.open()
        }

        function onLoginDialogRequested() {
            // Let any native auth popup finish closing before opening the
            // modal WebView2 dialog.
            Qt.callLater(function() { luoguBrowserDialog.openLogin() })
        }

        function onLogoutDialogRequested() {
            if (luoguBrowserDialog.submissionInProgress) {
                window.nativeModalActive = true
                ojLogoutConfirmDialog.open()
            } else {
                luoguBrowserDialog.startLogout()
            }
        }

        function onSubmissionDialogRequested(problemId) {
            luoguBrowserDialog.openSubmission(problemId, App.currentSource())
        }

        function onAutoPreviewRequested(problemId) {
            luoguBrowserDialog.startAutoSubmission(
                problemId, App.currentSource(), OJ.problemTitle, true)
        }

        function onResultPreviewRequested(recordId) {
            luoguBrowserDialog.previewResult(recordId)
        }

        function onRecordInspectRequested(recordId) {
            luoguBrowserDialog.inspectRecord(recordId)
        }

        function onAutoSubmitRequested() {
            luoguBrowserDialog.startAutoSubmission(
                OJ.problemId, App.currentSource(), OJ.problemTitle)
        }

        function onCaptchaDemoRequested(dataUrl) {
            luoguCaptchaDialog.presentWithImage(dataUrl)
        }

        function onNotificationRequested(message, isError) {
            toast.show(message, isError)
        }
    }

    Shortcut {
        sequence: StandardKey.New
        enabled: !confirmDialog.opened
        onActivated: App.newDocument()
    }
    Shortcut {
        sequence: StandardKey.Open
        enabled: !confirmDialog.opened
        onActivated: App.requestOpenDocument()
    }
    Shortcut {
        sequence: StandardKey.Save
        enabled: !confirmDialog.opened
        onActivated: App.saveDocument()
    }
    Shortcut {
        sequence: "Ctrl+Shift+S"
        enabled: !confirmDialog.opened
        onActivated: App.requestSaveDocumentAs()
    }
    Shortcut {
        sequence: "F9"
        enabled: !confirmDialog.opened
        onActivated: App.compile()
    }
    Shortcut {
        sequence: "F5"
        enabled: !confirmDialog.opened
        onActivated: App.run()
    }
    Shortcut {
        sequence: "Shift+F5"
        enabled: !confirmDialog.opened
        onActivated: App.stop()
    }
    Shortcut {
        sequence: "Ctrl+Alt+Up"
        enabled: !confirmDialog.opened && !ojAccessDialog.opened
        onActivated: problemSheet.maximizeSheet()
    }
    Shortcut {
        sequence: "Ctrl+Alt+Down"
        enabled: !confirmDialog.opened && !ojAccessDialog.opened
        onActivated: problemSheet.minimizeSheet()
    }
    Shortcut {
        sequence: "Ctrl+Alt+End"
        enabled: !confirmDialog.opened && !ojAccessDialog.opened
        onActivated: problemSheet.scrollProblemToBottom()
    }
    Shortcut {
        sequence: "Ctrl+Alt+Home"
        enabled: !confirmDialog.opened && !ojAccessDialog.opened
        onActivated: problemSheet.scrollProblemToTop()
    }
    Shortcut {
        sequence: "Ctrl+Shift+Enter"
        enabled: !confirmDialog.opened && !ojAccessDialog.opened
        onActivated: problemSheet.submitRequested()
    }

    Timer {
        id: startupCursorTimer
        interval: 300
        repeat: false
        onTriggered: {
            if (App.currentFilePath === "")
                editorPane.placeCursorInMainBody()
        }
    }

    Component.onCompleted: {
        editorPane.forceEditorFocus()
        editorPane.placeCursorInMainBody()
        startupCursorTimer.start()
    }
}
