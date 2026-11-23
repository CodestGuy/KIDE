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
    title: "KIDE"

    property bool forceClose: false
    property bool nativeModalActive: false
    property bool diagnosticsOpen: false
    property bool kstarsActive: false
    property bool pinnacleActive: false
    property bool pinnacleLoaded: false
    property var activeTopicProblems: []
    property string activeTopicName: ""
    property bool topicSidebarExpanded: true
    property var pendingTopicProblem: null
    readonly property bool pinnacleFixture: {
        const args = Qt.application.arguments || []
        return args.indexOf("--pinnacle-fixture") >= 0
    }
    readonly property bool pinnacleDraft: {
        const args = Qt.application.arguments || []
        return args.indexOf("--pinnacle-draft") >= 0
    }
    readonly property string pinnaclePreviewNode: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--pinnacle-hover" && i + 1 < args.length)
                return args[i + 1]
        }
        return ""
    }
    readonly property string pinnacleOpenProblem: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--pinnacle-open-problem" && i + 1 < args.length)
                return args[i + 1]
        }
        return ""
    }
    readonly property int pinnacleCloseAfter: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--pinnacle-close-after" && i + 1 < args.length)
                return Math.max(0, parseInt(args[i + 1]) || 0)
        }
        return 0
    }
    property bool kstarCookieRequestActive: false
    property bool kstarReloginCookiePending: false
    property bool kstarLoginExpected: false
    property string acRewardLastKey: ""
    // Only the supplied LightScan package is available.  The constant keeps the
    // splash swappable without touching the main-window flow.
    readonly property string startupAnimationStyle: "light-scan"
    property bool startupSplashDismissed: false

    readonly property int kstarsFixtureCount: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--kstars-fixture" && i + 1 < args.length) {
                const value = parseInt(args[i + 1])
                return isNaN(value) ? 0 : Math.max(0, value)
            }
            if (String(args[i]).indexOf("--kstars-fixture=") === 0) {
                const value = parseInt(String(args[i]).substring(18))
                return isNaN(value) ? 0 : Math.max(0, value)
            }
        }
        return 0
    }

    readonly property int acRewardDemoDifficulty: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--ac-reward-demo" && i + 1 < args.length) {
                const value = parseInt(args[i + 1])
                return isNaN(value) ? 3 : Math.max(0, Math.min(8, value))
            }
            if (String(args[i]).indexOf("--ac-reward-demo=") === 0) {
                const value = parseInt(String(args[i]).substring(17))
                return isNaN(value) ? 3 : Math.max(0, Math.min(8, value))
            }
        }
        return -1
    }
    readonly property bool acRewardDemoRepeat: {
        const args = Qt.application.arguments || []
        return args.indexOf("--ac-reward-demo-repeat") >= 0
    }
    readonly property real acRewardDemoExitProgress: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--ac-reward-demo-exit-progress" && i + 1 < args.length) {
                const value = parseFloat(args[i + 1])
                return isNaN(value) ? -1 : Math.max(0, Math.min(1, value))
            }
            if (String(args[i]).indexOf("--ac-reward-demo-exit-progress=") === 0) {
                const value = parseFloat(String(args[i]).substring(
                    "--ac-reward-demo-exit-progress=".length))
                return isNaN(value) ? -1 : Math.max(0, Math.min(1, value))
            }
        }
        return -1
    }
    readonly property int acRewardDemoDismissDelay: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--ac-reward-demo-dismiss-delay" && i + 1 < args.length)
                return Math.max(0, parseInt(args[i + 1]) || 0)
        }
        return 0
    }
    readonly property bool acRewardDemoFpsProbe: {
        const args = Qt.application.arguments || []
        return args.indexOf("--ac-reward-demo-fps") >= 0
    }
    readonly property string acRewardDemoSkin: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--ac-reward-demo-skin" && i + 1 < args.length)
                return args[i + 1]
        }
        return ""
    }
    readonly property bool acRewardDemoPending: {
        const args = Qt.application.arguments || []
        return args.indexOf("--ac-reward-demo-pending") >= 0
    }
    readonly property string acRewardDemoKind: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--ac-reward-demo-kind" && i + 1 < args.length)
                return args[i + 1] === "special" ? "special" : "plain"
        }
        return "plain"
    }

    // Visual-test only: fire the compile-success edge glow without compiling.
    readonly property bool editorSuccessDemo: {
        const args = Qt.application.arguments || []
        return args.indexOf("--editor-success-demo") >= 0
    }

    // Visual-test only: force the abyss editor error marker at a given line so
    // the tentacle/highlight can be screenshotted without a real compile.
    readonly property int editorErrorDemoLine: {
        const args = Qt.application.arguments || []
        for (let i = 0; i < args.length; ++i) {
            if (args[i] === "--editor-error-demo" && i + 1 < args.length) {
                const value = parseInt(args[i + 1])
                return isNaN(value) ? 5 : Math.max(1, value)
            }
        }
        return -1
    }

    function openDiagnostics() {
        diagnosticsOpen = true
    }

    Shortcut {
        sequence: "Ctrl+Shift+D"
        onActivated: window.openDiagnostics()
    }

    function makeFixtureProblems(count) {
        let list = []
        const total = Math.max(0, parseInt(count) || 0)
        for (let difficulty = 1; difficulty <= 8; ++difficulty) {
            const amount = Math.floor(total / 8) + (difficulty <= total % 8 ? 1 : 0)
            for (let i = 0; i < amount; ++i) {
                list.push({
                    "oj": "luogu",
                    "problem_id": "P" + (900000 + difficulty * 100000 + i),
                    "difficulty": difficulty
                })
            }
        }
        return list
    }

    function openKStars() {
        if (pinnacleActive)
            return
        if ((!KideAccount.loggedIn && kstarsFixtureCount === 0) || kstarsActive)
            return
        kstarsActive = true
        Qt.callLater(function() {
            if (kstarsLoader.item)
                kstarsLoader.item.forceActiveFocus()
        })
    }

    function openPinnacleRoad() {
        if ((!KideAccount.loggedIn && !pinnacleFixture && !pinnacleDraft)
                || pinnacleActive)
            return
        if ((pinnacleFixture || pinnacleDraft) && !OJ.loggedIn)
            OJ.setGuestMode()
        pinnacleLoaded = true
        pinnacleActive = true
        Qt.callLater(function() {
            if (pinnacleLoader.item)
                pinnacleLoader.item.forceActiveFocus()
        })
        if (pinnacleCloseAfter > 0) {
            pinnacleCloseTimer.interval = pinnacleCloseAfter
            pinnacleCloseTimer.start()
        }
    }

    function openPinnacleProblem(oj, problemId) {
        pinnacleActive = false
        Qt.callLater(function() {
            if (!problemSheet.openProblem(oj, problemId))
                toast.show("无法打开题目 " + oj + ":" + problemId, true)
            else
                Qt.callLater(window.restoreEditorFocus)
        })
    }

    function importTopicProblems(problems, name) {
        if (!problems || problems.length === 0)
            return
        activeTopicProblems = problems
        activeTopicName = name || ""
        topicSidebarExpanded = true
        pendingTopicProblem = null
        pinnacleActive = false
        Qt.callLater(window.restoreEditorFocus)
    }

    function selectTopicProblem(oj, problemId) {
        if (!oj || !problemId)
            return
        pendingTopicProblem = { oj: oj, problemId: problemId }
        if (problemSheet.openProblem(oj, problemId)
                || !OJ.loading)
            pendingTopicProblem = null
    }

    function retryPendingTopicProblem() {
        if (!pendingTopicProblem || OJ.loading)
            return
        const pending = pendingTopicProblem
        pendingTopicProblem = null
        Qt.callLater(function() {
            if (!window.pendingTopicProblem)
                window.selectTopicProblem(pending.oj, pending.problemId)
        })
    }

    function startKStarsSync() {
        if (!KideAccount.loggedIn) {
            toast.show("请先登录 KIDE 账号，再同步数据。", true)
            return
        }
        if (!OJ.loggedIn) {
            toast.show("请先登录洛谷账号，再同步数据。", true)
            return
        }
        if (OJ.loggedInUid.length === 0) {
            // The remembered "logged in" hint has no numeric UID.  Open the
            // existing Luogu login page instead of showing a red error; the
            // dialog now keeps polling until both username and UID are present.
            OJ.markLoginUnconfirmed("需要重新确认洛谷 UID")
            OJ.beginLogin()
            return
        }
        if (KStarSync.busy || kstarCookieRequestActive)
            return
        kstarCookieRequestActive = true
        // Read the already logged-in WebView2 profile's Cookie header without
        // navigating or displaying any Luogu page.  The controller then uses
        // that authenticated session for the background practice request.
        luoguBrowserDialog.requestSessionCookies(OJ.loggedInUid)
    }

    onWidthChanged: problemSheet.scheduleNativeRefresh()
    onHeightChanged: problemSheet.scheduleNativeRefresh()
    onVisibilityChanged: KideLoginMusic.setWindowMinimized(
                             visibility === Window.Minimized)

    function refreshSubmissionVerdict() {
        const scoreText = String(luoguBrowserDialog.scoreText).trim()
        const parsedScore = scoreText.length > 0 ? parseInt(scoreText, 10) : -1
        SubmissionVerdict.observe(
            luoguBrowserDialog.autoPhase,
            luoguBrowserDialog.judgeStatus,
            luoguBrowserDialog.autoMessage,
            luoguBrowserDialog.autoProblemId,
            OJ.problemId,
            OJ.platformId,
            luoguBrowserDialog.autoActive,
            isNaN(parsedScore) ? -1 : parsedScore)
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
            if (!luoguBrowserDialog.opened) {
                window.restoreEditorFocus()
                if (KStarSync.state === "waitingForLogin" && !OJ.loggedIn
                        && !kstarCookieRequestActive
                        && !kstarReloginCookiePending
                        && !kstarLoginExpected) {
                    kstarReloginCookiePending = false
                    kstarCookieRequestActive = false
                    KStarSync.luoguLoginCancelled()
                }
            }
        }
        function onLoginDetected(uid) {
            if (KStarSync.state !== "waitingForLogin")
                return
            kstarReloginCookiePending = true
            kstarCookieRequestActive = true
        }

        function onSessionCookiesReady(uid, cookieHeader) {
            kstarCookieRequestActive = false
            if (!KideAccount.loggedIn) {
                kstarReloginCookiePending = false
                toast.show("KIDE 登录状态已变化，请重新点击同步数据。", true)
                return
            }
            // The controller, not OJ's secondary auth token, owns continuation.
            // Even if OJ's confirmLoginWithUid was rejected, a valid new Luogu
            // session for the same UID is enough to continue this exact sync.
            if (KStarSync.state === "waitingForLogin") {
                kstarReloginCookiePending = false
                KStarSync.luoguLoginConfirmed(uid, cookieHeader)
                return
            }
            if (!OJ.loggedIn || uid !== OJ.loggedInUid) {
                kstarReloginCookiePending = false
                toast.show("洛谷登录状态已变化，请重新点击同步数据。", true)
                return
            }
            if (kstarReloginCookiePending) {
                kstarReloginCookiePending = false
                KStarSync.luoguLoginConfirmed(uid, cookieHeader)
            } else {
                KStarSync.startSync(uid, cookieHeader)
            }
        }

        function onSessionCookiesFailed(reason) {
            kstarCookieRequestActive = false
            if (kstarReloginCookiePending
                    || KStarSync.state === "waitingForLogin") {
                kstarReloginCookiePending = false
                KStarSync.reloginFailed(reason)
                return
            }
            toast.show(reason, true)
        }

        function onAcceptedSubmission(oj, problemId, recordId, difficulty, kideUsername) {
            // The dialog has already checked this is a terminal Accepted result
            // for the current KIDE account.  The controller rechecks auth and
            // persists/uploads asynchronously; it never touches the UI thread.
            KideAccount.recordAcceptedProblem(oj, problemId, recordId,
                                               difficulty, kideUsername,
                                               OJ.loggedInUid)
        }

        function onAcceptedReward(oj, problemId, recordId, difficulty,
                                  timeText, memoryText, codeLengthText) {
            // This signal is independent of KIDE cloud-record eligibility.
            // Only a terminal AC for the problem still visible may cover the
            // workspace; a late AC for an old problem must not interrupt it.
            const key = oj + "/" + problemId + "/" + recordId
            const sameOj = String(oj).toLowerCase() === String(OJ.platformId).toLowerCase()
            const sameProblem = String(problemId).trim().toLowerCase()
                    === String(OJ.problemId).trim().toLowerCase()
            if (!sameOj || !sameProblem || key === acRewardLastKey)
                return
            acRewardLastKey = key
            if (acLuckyStar.active)
                return
            // Start the data context only for the reward that is actually
            // shown, so a stale/background AC cannot poison the next one.
            AcSettlement.beginReward(oj, problemId, recordId,
                                     timeText, memoryText, codeLengthText)
            // Preview/manual record views still get the existing celebration,
            // but only a real cloud-eligible auto submission may claim a
            // permanent K-star.  The server is idempotent, but the client must
            // not turn a preview into an award in the first place.
            if (luoguBrowserDialog.cloudRecordEligible) {
                if (KideAccount.loggedIn && OJ.loggedInUid.length > 0) {
                    acLuckyStar.startPending(difficulty)
                    KStars.claim(oj, problemId, recordId, difficulty, OJ.loggedInUid)
                } else {
                    // No authenticated KIDE/OJ identity: this is a real OJ AC,
                    // but no server claim is possible.  Do not fabricate a star.
                    acLuckyStar.startAccepted(difficulty, "unconfirmed")
                }
            } else {
                // Preview/manual visual test only.
                acLuckyStar.start(difficulty)
            }
        }

        function onAutoPhaseChanged() {
            Qt.callLater(window.refreshSubmissionVerdict)
        }
        function onJudgeStatusChanged() {
            Qt.callLater(window.refreshSubmissionVerdict)
        }
        function onScoreTextChanged() {
            Qt.callLater(window.refreshSubmissionVerdict)
        }
        function onAutoProblemIdChanged() {
            Qt.callLater(window.refreshSubmissionVerdict)
        }
        function onAutoActiveChanged() {
            Qt.callLater(window.refreshSubmissionVerdict)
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
            onKStarsRequested: window.openKStars()
            onKStarsSyncRequested: window.startKStarsSync()
            onPinnacleRoadRequested: window.openPinnacleRoad()
            onSubmitRequested: problemSheet.submitRequested()
        }

        Item {
            id: workspace
            Layout.fillWidth: true
            Layout.fillHeight: true

            RowLayout {
                id: workspaceRow
                anchors.fill: parent
                spacing: 0

                ProblemSidebar {
                    id: topicSidebar
                    Layout.fillHeight: true
                    Layout.preferredWidth: window.activeTopicProblems.length > 0
                        ? topicSidebar.animatedWidth : 0
                    visible: window.activeTopicProblems.length > 0
                    expanded: window.topicSidebarExpanded
                    expandedWidth: Math.min(270, Math.max(230, window.width * 0.18))
                    problems: window.activeTopicProblems
                    title: window.activeTopicName
                    activeOj: OJ.platformId
                    activeProblemId: OJ.problemId

                    onProblemSelected: function(oj, problemId) {
                        window.selectTopicProblem(oj, problemId)
                    }
                    onToggleRequested: {
                        window.topicSidebarExpanded = !window.topicSidebarExpanded
                    }
                }

                SplitView {
                    id: splitView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    orientation: Qt.Vertical

                    handle: Rectangle {
                        // The console is hidden in the abyss editor, so the
                        // split handle collapses with it and takes no height.
                        implicitHeight: consolePanel.visible ? 5 : 0
                        color: Theme.background
                        visible: consolePanel.visible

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
                        onDiagnosticsRequested: window.openDiagnostics()
                    }

                    // Console output now surfaces through the abyss error
                    // tentacle (errors) and the edge glow (success), so the
                    // in-window console panel is hidden.  It stays instantiated
                    // and attached so compile/run wiring is unchanged.
                    ConsolePanel {
                        id: consolePanel
                        visible: false
                        SplitView.preferredHeight: 0
                        SplitView.minimumHeight: 0
                        SplitView.maximumHeight: 0
                    }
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
                nativeSuspended: topBar.authMenuOpen || topBar.platformMenuOpen
                                 || startupSplashLoader.active
                                 || window.kstarsActive
                                 || window.pinnacleActive || acLuckyStar.active
                                 || window.diagnosticsOpen
                onSubmitRequested: {
                    if (!OJ.loggedIn) {
                        OJ.beginLogin()
                    } else {
                        luoguBrowserDialog.startAutoSubmission(
                            OJ.problemId, App.currentSource(), OJ.problemTitle)
                    }
                }
            }

            Loader {
                id: pinnacleLoader
                anchors.fill: parent
                z: 100
                active: window.pinnacleActive || window.pinnacleLoaded
                visible: window.pinnacleActive
                sourceComponent: PinnacleRoadPage {
                    active: window.pinnacleActive
                    fixtureMode: window.pinnacleFixture
                    draftMode: window.pinnacleDraft
                    previewNodeId: window.pinnaclePreviewNode
                    autoOpenProblem: window.pinnacleOpenProblem
                    onClosed: {
                        window.pinnacleActive = false
                        Qt.callLater(window.restoreEditorFocus)
                    }
                    onProblemActivated: function(oj, problemId) {
                        window.openPinnacleProblem(oj, problemId)
                    }
                    onProblemsImported: function(problems, name) {
                        window.importTopicProblems(problems, name)
                    }
                }
            }

        }

        StatusBar {
            id: statusBar
            Layout.fillWidth: true
            Layout.preferredHeight: window.pinnacleActive ? 0 : Theme.statusBarHeight
            visible: !window.pinnacleActive
            cursorLine: editorPane.cursorLine
            cursorColumn: editorPane.cursorColumn
        }
    }

    // The K-star experience is a top-level client-area overlay.  Keeping it in
    // a Loader means closing it releases the scene-graph node and atlas texture
    // while the IDE itself remains untouched.
    Loader {
        id: kstarsLoader
        anchors.fill: parent
        z: 10000
        active: window.kstarsActive
        sourceComponent: KStarsOverlay {
            fixtureMode: window.kstarsFixtureCount > 0
            fixtureProblems: window.makeFixtureProblems(window.kstarsFixtureCount)
            onClosed: {
                window.kstarsActive = false
                Qt.callLater(window.restoreEditorFocus)
            }
        }
    }

    Timer {
        id: pinnacleCloseTimer
        repeat: false
        onTriggered: {
            if (window.pinnacleActive && pinnacleLoader.item)
                pinnacleLoader.item.closePage()
        }
    }

    Connections {
        target: KideAccount
        function onLoginSucceeded() {
            TopicSheets.sync()
            // Test-fixture launch only.  Production launches have no argument
            // and therefore never auto-open the star field.
            if (window.kstarsFixtureCount > 0)
                Qt.callLater(window.openKStars)
            if (window.pinnacleFixture)
                Qt.callLater(window.openPinnacleRoad)
            if (window.pinnacleDraft)
                Qt.callLater(window.openPinnacleRoad)
        }
        function onSessionChanged() {
            AcSettlement.noteAccountIdentity(KideAccount.currentUser,
                                              OJ.loggedInUid)
            // A submission verdict belongs to the KIDE account that started
            // it.  Never leave the inline submit button disabled with the
            // previous account's judging state after logout/account switch.
            SubmissionVerdict.reset()
        }
    }

    // Top-level overlay, not an independent startup window.  Loader removal
    // releases the Canvas and its two PNG textures after the fade completes.
    Loader {
        id: startupSplashLoader
        anchors.fill: parent
        z: 9999
        active: !window.startupSplashDismissed
                && window.startupAnimationStyle === "light-scan"
                && !window.pinnacleFixture && !window.pinnacleDraft
                && window.editorErrorDemoLine < 0 && !window.editorSuccessDemo
        sourceComponent: KideStartupOverlay {
            anchors.fill: parent
            onLoginPresented: KideLoginMusic.startForLogin()
            onFinished: {
                window.startupSplashDismissed = true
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
            window.startupSplashDismissed = false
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
            if (KStarSync.state === "waitingForLogout")
                KStarSync.reloginFailed("已取消洛谷退出登录，数据同步未完成。")
        }
    }

    LuoguBrowserDialog {
        id: luoguBrowserDialog
        nativeSuspended: window.kstarsActive || window.pinnacleActive
                         || acLuckyStar.active || window.diagnosticsOpen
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
            LocalJudge.reset()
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

        function onAuthChanged() {
            AcSettlement.noteAccountIdentity(KideAccount.currentUser,
                                              OJ.loggedInUid)
            if (!OJ.loggedIn)
                SubmissionVerdict.reset()
            if (KStarSync.state === "waitingForLogout") {
                if (OJ.authStateName === "logoutFailed") {
                    // The login window clears the stale profile cookies before
                    // showing /auth/login, so a page-level logout verification
                    // failure must not block the re-login and sync.
                    kstarLoginExpected = true
                    KStarSync.luoguLogoutCompleted()
                } else if (OJ.authStateName === "loggedOut"
                           || OJ.authStateName === "guest") {
                    kstarLoginExpected = true
                    KStarSync.luoguLogoutCompleted()
                }
            } else if (KStarSync.state === "waitingForLogin") {
                if (OJ.loggedIn && OJ.loggedInUid.length > 0
                        && !kstarReloginCookiePending) {
                    kstarReloginCookiePending = true
                    kstarCookieRequestActive = true
                    if (luoguBrowserDialog.pendingLoginUid.length === 0)
                        luoguBrowserDialog.requestSessionCookies(OJ.loggedInUid)
                }
            }
            KStarSync.luoguSessionChanged(OJ.loggedInUid)
        }

        function onProblemChanged() {
            SubmissionVerdict.reset()
            LocalJudge.reset()
        }

        function onLoadingChanged() {
            if (!OJ.loading)
                window.retryPendingTopicProblem()
        }

        function onProblemLoadFinished(success) {
            if (success) {
                AcSettlement.beginPractice(OJ.platformId, OJ.problemId,
                                           KideAccount.currentUser,
                                           OJ.loggedInUid)
            }
        }

        function onPlatformChanged() {
            SubmissionVerdict.reset()
            LocalJudge.reset()
        }

        function onAccessDialogRequested() {
            window.nativeModalActive = true
            ojAccessDialog.open()
        }

        function onLoginDialogRequested() {
            // A K-star relogin must keep the native dialog open until the new
            // session Cookie has been read, so the same sync can continue.
            kstarLoginExpected = false
            luoguBrowserDialog.requireSessionCookiesOnLogin =
                (KStarSync.state === "waitingForLogin")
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
            // K-star relogin deliberately proceeds through the login window
            // even when the page-level logout verification is inconclusive;
            // the login window performs its own forced logout.  Do not show a
            // red "logout failed" toast for this internal step.
            if (KStarSync.state === "waitingForLogout")
                return
            toast.show(message, isError)
        }
    }

    Connections {
        target: KStarSync

        function onLogoutRequested() {
            OJ.requestLogout()
        }        function onLoginRequested() {
            // confirmLogoutForPlatform emits authChanged before it invalidates
            // the old auth request.  Starting login synchronously here lets that
            // cleanup invalidate the brand-new login token, so the subsequent
            // confirmLoginWithUid is silently rejected and K-star never resumes.
            Qt.callLater(function() {
                if (KStarSync.state === "waitingForLogin")
                    OJ.beginLogin()
            })
        }

        function onFinished(message, error) {
            // If the hidden cookie-probe popup was only held for this sync,
            // release it now.  Once openLogin() runs, the flag is cleared and
            // the real login page is not closed here.
            kstarReloginCookiePending = false
            kstarCookieRequestActive = false
            kstarLoginExpected = false
            luoguBrowserDialog.requireSessionCookiesOnLogin = false
            luoguBrowserDialog.closeSyncCookieProbe()
            toast.show(message, error)
        }
    }

    Connections {
        target: KStars
        function onClaimFinished(oj, problemId, recordId, ok, newlyAwarded,
                                 skinId, asset, error) {
            if (!acLuckyStar.active || acLuckyStar.state !== "flash")
                return
            if (String(recordId) !== String(AcSettlement.recordId))
                return
            if (ok) {
                if (newlyAwarded)
                    acLuckyStar.applyAwardSkin(asset, "star", "new",
                                               KStars.skinKind(skinId))
                else
                    acLuckyStar.applyAwardSkin("", "accepted", "repeat")
            } else {
                // Unconfirmed is not "already owned".  Show the OJ-success
                // fallback and let the persisted retry/collection path finish.
                acLuckyStar.applyAwardSkin("", "accepted", "unconfirmed")
            }
        }
    }

    Shortcut {
        sequence: "Esc"
        enabled: window.kstarsActive
        onActivated: {
            if (kstarsLoader.item)
                kstarsLoader.item.close()
        }
    }

    Shortcut {
        sequence: StandardKey.New
        enabled: !confirmDialog.opened && !window.kstarsActive
        onActivated: App.newDocument()
    }
    Shortcut {
        sequence: StandardKey.Open
        enabled: !confirmDialog.opened && !window.kstarsActive
        onActivated: App.requestOpenDocument()
    }
    Shortcut {
        sequence: StandardKey.Save
        enabled: !confirmDialog.opened && !window.kstarsActive
        onActivated: App.saveDocument()
    }
    Shortcut {
        sequence: "Ctrl+Shift+S"
        enabled: !confirmDialog.opened && !window.kstarsActive
        onActivated: App.requestSaveDocumentAs()
    }
    Shortcut {
        sequence: "F9"
        enabled: !confirmDialog.opened && !window.kstarsActive
        onActivated: App.compile()
    }
    Shortcut {
        sequence: "F5"
        enabled: !confirmDialog.opened && !window.kstarsActive
        onActivated: App.run()
    }
    Shortcut {
        sequence: "Shift+F5"
        enabled: !confirmDialog.opened && !window.kstarsActive
        onActivated: App.stop()
    }
    Shortcut {
        sequence: "Ctrl+Alt+Up"
        enabled: !confirmDialog.opened && !window.kstarsActive && !ojAccessDialog.opened
        onActivated: problemSheet.maximizeSheet()
    }
    Shortcut {
        sequence: "Ctrl+Alt+Down"
        enabled: !confirmDialog.opened && !window.kstarsActive && !ojAccessDialog.opened
        onActivated: problemSheet.minimizeSheet()
    }
    Shortcut {
        sequence: "Ctrl+Alt+End"
        enabled: !confirmDialog.opened && !window.kstarsActive && !ojAccessDialog.opened
        onActivated: problemSheet.scrollProblemToBottom()
    }
    Shortcut {
        sequence: "Ctrl+Alt+Home"
        enabled: !confirmDialog.opened && !window.kstarsActive && !ojAccessDialog.opened
        onActivated: problemSheet.scrollProblemToTop()
    }
    Shortcut {
        sequence: "Ctrl+Shift+Enter"
        enabled: !confirmDialog.opened && !window.kstarsActive && !ojAccessDialog.opened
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

    // Visual-test only: fire the compile-success glow after layout settles.
    Timer {
        id: successDemoTimer
        interval: 700
        repeat: false
        onTriggered: App.demoSuccessPulse()
    }

    Timer {
        id: acRewardDemoTimer
        interval: 3000
        repeat: false
        onTriggered: {
            AcSettlement.beginDemo()
            if (acRewardDemoPending) {
                acLuckyStar.startPending(acRewardDemoDifficulty)
                acRewardDemoApplyTimer.start()
            } else if (acRewardDemoExitProgress >= 0)
                acLuckyStar.previewExitProgress(acRewardDemoExitProgress)
            else if (acRewardDemoRepeat)
                acLuckyStar.startAccepted(acRewardDemoDifficulty, "repeat")
            else
                acLuckyStar.start(acRewardDemoDifficulty, acRewardDemoSkin,
                                  acRewardDemoKind)
            if (acRewardDemoDismissDelay > 0) {
                acRewardDemoDismissTimer.interval = acRewardDemoDismissDelay
                acRewardDemoDismissTimer.start()
            }
        }
    }

    Timer {
        id: acRewardDemoApplyTimer
        interval: 320
        repeat: false
        onTriggered: {
            if (acLuckyStar.active)
                acLuckyStar.applyAwardSkin(acRewardDemoSkin, "star", "new",
                                           acRewardDemoKind)
        }
    }

    Timer {
        id: acRewardDemoDismissTimer
        interval: 0
        repeat: false
        onTriggered: acLuckyStar.dismiss()
    }

    // On-demand compiler diagnostics.  The console and status bar remain
    // hidden by design; this overlay is opened only from the failure callout or
    // Ctrl+Shift+D and shows the raw compiler output without adding a status
    // indicator to the main window.
    Item {
        id: diagnosticsOverlay
        parent: window.contentItem
        anchors.fill: parent
        z: 20000
        visible: window.diagnosticsOpen

        Rectangle {
            anchors.fill: parent
            color: "#B8000000"

            MouseArea {
                anchors.fill: parent
                onClicked: window.diagnosticsOpen = false
            }
        }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(window.width - 80, 980)
            height: Math.min(window.height - 80, 620)
            radius: 8
            color: Theme.panelBackground
            border.width: 1
            border.color: Qt.rgba(0.24, 0.94, 0.77, 0.42)

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    Layout.leftMargin: 14
                    Layout.rightMargin: 10
                    spacing: 8

                    Text {
                        text: "编译诊断"
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        font.weight: Font.Medium
                        Layout.alignment: Qt.AlignVCenter
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        text: "关闭"
                        color: Theme.textMuted
                        font.pixelSize: 12
                        Layout.alignment: Qt.AlignVCenter
                        Accessible.name: "关闭编译诊断"

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: window.diagnosticsOpen = false
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.border
                }

                Flickable {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentWidth: width
                    contentHeight: diagnosticsOutput.height

                    TextArea {
                        id: diagnosticsOutput
                        width: parent.width
                        height: Math.max(implicitHeight, parent.height)
                        readOnly: true
                        selectByMouse: true
                        persistentSelection: true
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        background: null
                        text: App.consoleText
                        color: Theme.textPrimary
                        selectionColor: Theme.selection
                        selectedTextColor: Theme.textPrimary
                        font.family: App.monoFontFamily
                        font.pixelSize: 12
                        leftPadding: 14
                        rightPadding: 14
                        topPadding: 10
                        bottomPadding: 12
                    }
                }
            }
        }

        Shortcut {
            sequence: "Escape"
            enabled: window.diagnosticsOpen
            onActivated: window.diagnosticsOpen = false
        }
    }

    AcLuckyStarOverlay {
        id: acLuckyStar
        parent: window.contentItem
        x: 0
        y: 0
        width: window.contentItem.width
        height: window.contentItem.height
        z: 30000
        fpsProbeEnabled: window.acRewardDemoFpsProbe
        onDismissed: Qt.callLater(function() {
            // Do not leave focus on the disappeared overlay.
            editorPane.forceEditorFocus()
            // Reset the editor error marker after the AC celebration so the
            // tentacle does not linger over a problem the user just solved.
            App.dismissCompileError()
        })
    }

    Component.onCompleted: {
        editorPane.forceEditorFocus()
        editorPane.placeCursorInMainBody()
        startupCursorTimer.start()
        // Visual-fixture launches are intentionally test-only and bypass the
        // login gate; normal launches never have this argument.
        if (acRewardDemoDifficulty >= 0)
            acRewardDemoTimer.start()
        if (kstarsFixtureCount > 0)
            Qt.callLater(openKStars)
        if (pinnacleFixture)
            Qt.callLater(openPinnacleRoad)
        if (pinnacleDraft)
            Qt.callLater(openPinnacleRoad)
        if (editorSuccessDemo) {
            // Delay so the window is laid out before the one-shot glow plays.
            successDemoTimer.start()
        }
        if (editorErrorDemoLine > 0) {
            // Load a realistic C++ program, then force the error marker on the
            // configured line so the tentacle can be screenshotted.
            const demoLines = [
                "#include <iostream>",
                "#include <vector>",
                "using namespace std;",
                "",
                "int main() {",
                "    int n;",
                "    cin >> n;",
                "",
                "    vector<int> a(n);",
                "    for (int i = 0; i < n; i++) {",
                "        cin >> a[i];",
                "    }",
                "",
                "    int sum = 0;",
                "    for (int i = 0; i < n; i++) {",
                "        sum += b[i];",
                "    }",
                "",
                "    cout << sum << \"\\n\";",
                "    return 0;",
                "}"
            ]
            const src = demoLines.join("\n") + "\n"
            App.updateSource(src)
            editorPane.replaceText(src)
            Qt.callLater(function () {
                App.demoCompileError(editorErrorDemoLine, 17,
                                     "'b' was not declared in this scope")
            })
        }
    }
}
