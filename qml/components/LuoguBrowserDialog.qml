import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0
import KIDE.Web 1.0

// Official Luogu pages are displayed in the real embedded Edge WebView2.
// Login, captcha and submission happen on the official page; this dialog never
// creates a fake login form and never auto-clicks the final submit button.
Dialog {
    id: root

    property string mode: "login" // login | submit
    property string problemId: ""
    property string sourceCode: ""
    property string statusText: ""
    property string recordId: ""
    property string judgeStatus: ""
    property string scoreText: ""
    property string timeText: ""
    property string memoryText: ""
    property string languageText: ""
    property string codeLengthText: ""
    property string pointsText: ""
    property bool probing: false
    property int extractAttempts: 0

    // One-click submission state.  The same WebView2 is kept as a hidden
    // browser session during the normal flow; these properties feed the
    // inline verdict on the top-bar submit button instead of showing the
    // official page.
    signal captchaImageReady(string dataUrl)
    signal captchaVerifyFailed(string message)
    signal captchaVerified()
    // Emitted only after the existing official-record reader has observed the
    // explicit terminal Accepted status for this exact record/problem.
    signal acceptedSubmission(string oj, string problemId, string recordId,
                              int difficulty, string kideUsername)
    // Visual reward is independent of KIDE cloud-record eligibility.  A real
    // terminal AC must still produce the celebration even when the user is not
    // logged into a KIDE cloud account.
    signal acceptedReward(string oj, string problemId, string recordId,
                          int difficulty, string timeText, string memoryText,
                          string codeLengthText)
    signal sessionCookiesReady(string uid, string cookieHeader)
    signal sessionCookiesFailed(string reason)
    signal loginDetected(string uid)

    property string cookieRequestUid: ""
    property int cookieRequestAttempts: 0
    property bool requireSessionCookiesOnLogin: false
    property bool preparingLogin: false
    property bool prepareLogoutIssued: false
    property string pendingLoginUid: ""
    property string pendingLoginUser: ""
    property bool cookieProbeOpened: false
    property bool cookieProbeHeldOpen: false
    property real cookieProbeSavedX: 0
    property real cookieProbeSavedY: 0
    property real cookieProbeSavedOpacity: 1
    property bool cookieProbeSavedModal: false
    property bool autoActive: false
    property bool autoHidden: false
    // True only when the full official page is intentionally shown to the
    // user.  Main.qml hides ProblemSheet while this is true, because a QML
    // sheet cannot be placed above a native WebView2 child HWND.
    property bool pageVisible: false
    // Set while the K-star overlay is covering the client area.  The native
    // WebView2 child is hidden without destroying its session or cookies.
    property bool nativeSuspended: false
    // Compact official-page mode: only the central CAPTCHA form is visible.
    // The page remains the real Luogu page; CSS masks the rest.
    property bool captchaOnly: false
    property bool captchaActive: false
    property bool captchaVerifying: false
    property int captchaTaskId: 0
    property string autoPhase: "Idle"
    property string autoMessage: ""
    property string autoProblemId: ""
    property string autoProblemTitle: ""
    property int autoProblemDifficulty: -1
    property string submissionKideUser: ""
    property bool cloudRecordEligible: false
    property bool acceptedRecorded: false
    property bool terminalRecorded: false
    property bool autoSubmitTriggered: false
    property bool autoFillStarted: false
    property bool autoPendingLogin: false
    property bool autoPreview: false
    property bool manualRecordView: false
    property int autoConfirmTicks: 0
    property int judgePolls: 0
    property int judgeDetailPolls: 0
    property int settlementDetailPolls: 0
    property int pageLoadRetries: 0
    property int captchaVerifyTicks: 0
    property int captchaProbeAttempts: 0
    property int showPageTicks: 0
    property int captchaCssTicks: 0
    property int autoFillRetries: 0
    property int fillRequestId: 0
    property int autoGeneration: 0
    property int languageRetries: 0
    property int fillVerifyRetries: 0
    property bool logoutActive: false
    property string logoutPlatformId: ""
    property int logoutAttempts: 0
    property bool logoutPostIssued: false
    readonly property bool submissionInProgress: autoActive
        && autoPhase !== "Finished" && autoPhase !== "Failed"
        && autoPhase !== "Cancelled" && autoPhase !== "NeedLogin"

    readonly property string loginUrl: "https://www.luogu.com.cn/auth/login"
    readonly property string baseProblemUrl: "https://www.luogu.com.cn/problem/"

    function resetDialogForVisibleUse() {
        root.opacity = 1
        root.autoHidden = false
        root.modal = true
        root.x = parent ? Math.round((parent.width - width) / 2) : 0
        root.y = parent ? Math.round((parent.height - height) / 2) : 0
    }

    function recenterVisibleDialog() {
        // Hidden cookie/logout probes deliberately live off-screen.  Only
        // re-centre a dialog the user can actually see, so resizing the main
        // window does not leave it drifted toward a corner.
        if (!root.opened || !root.pageVisible || root.autoHidden
                || root.logoutActive || root.cookieProbeOpened
                || !root.parent)
            return
        root.x = Math.round((root.parent.width - root.width) / 2)
        root.y = Math.round((root.parent.height - root.height) / 2)
    }

    function openLogin() {
        // If a hidden cookie probe is still open, it becomes the visible login
        // dialog instead of being closed and reopened (which races a late close
        // against the freshly opened native login page).
        cookieProbeOpened = false
        cookieProbeHeldOpen = false
        pendingLoginUid = ""
        pendingLoginUser = ""
        preparingLogin = false
        prepareLogoutIssued = false
        autoHidden = false
        resetDialogForVisibleUse()
        pageVisible = true
        mode = "login"
        problemId = ""
        sourceCode = ""
        recordId = ""
        judgeStatus = ""
        scoreText = ""
        timeText = ""
        memoryText = ""
        languageText = ""
        codeLengthText = ""
        pointsText = ""
        statusText = "正在打开洛谷官方登录页…"
        open()
        // Never show an authenticated Luogu page under the login title.  Load
        // the home page with the native web hidden, perform the official logout
        // there, clear the profile cookies, then navigate to /auth/login.
        preparingLogin = true
        prepareLogoutIssued = false
        autoHidden = true
        loginFallbackTimer.start()
        web.navigateTo("https://www.luogu.com.cn/")
    }

    function forceLogoutForLogin() {
        if (!root.preparingLogin || root.prepareLogoutIssued)
            return
        root.prepareLogoutIssued = true
        root.statusText = "正在退出旧洛谷会话并准备登录页…"
        web.runJavaScript(
            "(function(){try{" +
            " const visible=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            " const logout=Array.from(document.querySelectorAll('a,button')).find(function(e){return /退出登录/.test((e.textContent||'').trim())&&visible(e);});" +
            " if(logout){logout.click();return 'clicked';}" +
            " const token=(document.querySelector('meta[name=\"csrf-token\"]')||{}).content||'';" +
            " if(!token)return 'no-token';" +
            " fetch('/auth/logout',{method:'POST',credentials:'same-origin',headers:{'X-CSRF-Token':token,'X-Requested-With':'XMLHttpRequest'}}).catch(function(){});" +
            " return 'posted';}catch(e){return 'error';}})()",
            function(result) {
                if (root.preparingLogin)
                    loginNavigateTimer.restart()
            })
    }

    function openSubmission(id, code) {
        cookieProbeOpened = false
        cookieProbeHeldOpen = false
        resetDialogForVisibleUse()
        pageVisible = true
        mode = "submit"
        problemId = id
        sourceCode = code
        recordId = ""
        judgeStatus = ""
        scoreText = ""
        timeText = ""
        memoryText = ""
        languageText = ""
        codeLengthText = ""
        pointsText = ""
        statusText = "代码快照已创建；请在官方页面检查语言并手动提交。"
        open()
        Qt.callLater(function() {
            web.refreshGeometry()
            web.ensureVisible()
            web.raiseToTop()
            web.focusWebView()
        })
        web.url = baseProblemUrl + id
    }

    function requestSessionCookies(uid) {
        if (String(uid).trim().length === 0) {
            sessionCookiesFailed("未能确认当前洛谷 UID。")
            return
        }
        root.cookieRequestUid = String(uid).trim()
        root.cookieRequestAttempts = 0
        cookieRequestTimer.restart()
        if (!root.opened) {
            // A closed Dialog's content item may not have a native host yet.
            // Open it entirely off-screen and non-modal for the cookie read;
            // no Luogu URL is ever assigned, so no page can be displayed.
            root.cookieProbeSavedX = root.x
            root.cookieProbeSavedY = root.y
            root.cookieProbeSavedOpacity = root.opacity
            root.cookieProbeSavedModal = root.modal
            root.cookieProbeOpened = true
            root.cookieProbeHeldOpen = false
            root.x = -10000
            root.y = -10000
            root.opacity = 0
            root.modal = false
            root.open()
        }
        // The WebView2 profile already contains the logged-in Luogu session.
        // Reading its cookie jar does not navigate or display any page.
        web.requestCookies("https://www.luogu.com.cn/")
    }

    function closeCookieProbeAndRestore() {
        if (!root.cookieProbeOpened)
            return
        root.cookieProbeOpened = false
        root.cookieProbeHeldOpen = false
        root.close()
        root.x = root.cookieProbeSavedX
        root.y = root.cookieProbeSavedY
        root.opacity = root.cookieProbeSavedOpacity
        root.modal = root.cookieProbeSavedModal
    }

    function closeSyncCookieProbe() {
        if (root.cookieProbeHeldOpen)
            root.closeCookieProbeAndRestore()
    }

    function startLogout() {
        if (root.logoutActive || OJ.authStateName !== "loggingOut")
            return
        root.logoutActive = true
        root.logoutPlatformId = OJ.platformId
        root.logoutAttempts = 0
        root.logoutPostIssued = false
        root.mode = "logout"
        root.statusText = "正在请求洛谷官方退出登录…"
        root.pageVisible = false
        root.captchaOnly = false
        root.autoHidden = false
        // Stop pending submission/captcha polling, but keep autoSubmitTriggered
        // and recordId intact so an already accepted submission is never resent.
        autoConfirmTimer.stop()
        judgePollTimer.stop()
        openPageTimer.stop()
        fillTimer.stop()
        languageTimer.stop()
        fillTimeoutTimer.stop()
        fillVerifyTimer.stop()
        extractTimer.stop()
        settlementDetailTimer.stop()
        autoTriggerTimer.stop()
        captchaProbeTimer.stop()
        captchaRefreshTimer.stop()
        captchaVerifyTimer.stop()
        captchaCssTimer.stop()
        if (root.autoActive) {
            root.autoActive = false
            root.autoPhase = "Cancelled"
            root.autoMessage = "已请求退出登录；未完成的页面操作已停止。"
        }
        // Keep the native controller visible for initialization, but move the
        // whole dialog off-screen.  Logout is an official-page operation and
        // must not disrupt the public problem sheet.
        root.opacity = 0
        root.modal = false
        root.x = -10000
        root.y = -10000
        root.open()
        logoutPageTimer.start()
        logoutVerifyTimer.stop()
        if (String(web.currentUrl).indexOf("https://www.luogu.com.cn/") === 0)
            web.reload()
        else
            web.navigateTo("https://www.luogu.com.cn/")
    }

    function performOfficialLogout() {
        if (!root.logoutActive)
            return
        logoutVerifyTimer.stop()
        logoutPageTimer.restart()
        root.statusText = "正在调用洛谷官方退出接口…"
        web.runJavaScript(
            "(function(){" +
            "try{" +
            " const visible=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            " const nodes=Array.from(document.querySelectorAll('a,button'));" +
            " const logout=nodes.find(function(e){return /退出登录/.test((e.textContent||'').trim())&&visible(e);});" +
            " if(logout){window.__kideLogoutState='clicked';logout.click();return 'clicked';}" +
            " const token=(document.querySelector('meta[name=\"csrf-token\"]')||{}).content||'';" +
            " if(!token){window.__kideLogoutState='no-token';return 'no-token';}" +
            " window.__kideLogoutState='posting';" +
            " fetch('/auth/logout',{method:'POST',credentials:'same-origin',headers:{'X-CSRF-Token':token,'X-Requested-With':'XMLHttpRequest'}})" +
            "  .then(function(r){window.__kideLogoutState='status:'+r.status;return r.text();})" +
            "  .then(function(){window.__kideLogoutStateDone=true;})" +
            "  .catch(function(e){window.__kideLogoutState='error';});" +
            " return 'posted';" +
            "}catch(e){window.__kideLogoutState='exception';return 'error';}})()",
            function(result) {
                const value = String(root.decodedResult(result))
                root.logoutPostIssued = value === "posted" || value === "clicked"
                root.statusText = value === "no-token"
                    ? "未找到官方安全令牌，正在检查会话结果…"
                    : "等待洛谷确认退出结果…"
                logoutVerifyTimer.start()
            })
    }

    function verifyLogout() {
        if (!root.logoutActive)
            return
        logoutVerifyTimer.stop()
        web.runJavaScript(
            "(function(){" +
            "try{" +
            " const visible=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            " const login=document.querySelector('a[href*=\"/auth/login\"]');" +
            " if(login&&visible(login))return '';" +
            " const links=Array.from(document.querySelectorAll('a[href]'));" +
            " const labels=/^(个人中心|用户设置|练习情况|我的题库|收藏夹|通知|主页|个人主页|退出登录|登录|注册)$/;" +
            " for(const e of links){" +
            "  const href=e.getAttribute('href')||'';" +
            "  if(!/^\\/user\\/[0-9]+$/.test(href)||!visible(e))continue;" +
            "  const t=(e.getAttribute('data-user-name')||e.textContent||'').trim();" +
            "  if(t&&!labels.test(t))return t;" +
            " }" +
            " const named=document.querySelector('.user-name, [data-user-name]');" +
            " if(named){const t=(named.getAttribute('data-user-name')||named.textContent||'').trim();if(t&&!labels.test(t))return t;}" +
            " return '';" +
            "}catch(e){return '';}})()",
            function(result) {
                if (!root.logoutActive)
                    return
                const user = String(root.decodedResult(result)).trim()
                if (user.length === 0) {
                    root.logoutActive = false
                    root.logoutPostIssued = false
                    logoutPageTimer.stop()
                    root.statusText = "已通过洛谷官方退出登录。"
                    OJ.confirmLogoutForPlatform(root.logoutPlatformId)
                    root.close()
                    return
                }

                // The official page still exposes a logged-in user.  Do not
                // clear cookies: report a retryable failure instead.
                root.finishLogoutFailure("官方页面仍显示已登录账号：" + user)
            })
    }

    function finishLogoutFailure(message) {
        if (!root.logoutActive)
            return
        root.logoutActive = false
        root.logoutPostIssued = false
        logoutVerifyTimer.stop()
        logoutPageTimer.stop()
        root.statusText = message
        if (KStarSync.state === "waitingForLogout") {
            // K-star already has a forced-logout login window ready.  Treat the
            // browser-side verification as inconclusive instead of stopping and
            // leaving the OJ state at LogoutFailed.
            OJ.confirmLogoutForPlatform(root.logoutPlatformId)
            root.close()
            return
        }
        OJ.failLogoutForPlatform(root.logoutPlatformId, message)
        root.close()
    }

    function startAutoSubmission(id, code, title, preview) {
        if (autoActive) {
            // A completed task can be restarted.  An Open page that never
            // triggered a submit may also be retried.  A task for another
            // problem may be detached from the UI without cancelling its
            // already-created remote submission; the user is explicitly
            // starting a new submission context.
            const retryable = autoPhase === "Finished"
                || autoPhase === "Cancelled"
                || autoPhase === "NeedLogin"
                || autoPhase === "ManualRequired"
                || (autoPhase === "OpeningOfficialPage" && !autoSubmitTriggered)
                || (autoPhase === "Failed" && !autoSubmitTriggered)
            const accountChanged = submissionKideUser.length > 0
                && KideAccount.currentUser !== submissionKideUser
            const differentProblem = String(id) !== autoProblemId
            if (!retryable && !differentProblem && !accountChanged)
                return
            autoActive = false
            autoSubmitTriggered = false
            captchaActive = false
            autoHidden = true
            autoConfirmTimer.stop()
            captchaProbeTimer.stop()
            captchaVerifyTimer.stop()
            captchaResyncTimer.stop()
            judgePollTimer.stop()
            openPageTimer.stop()
            recordReloadTimer.stop()
            extractTimer.stop()
            // Do not close the dialog here.  close() is asynchronous and a
            // following open()/navigate() can be swallowed by the close event,
            // leaving the card stuck at OpeningOfficialPage.  Reuse the open
            // WebView2 session and reset it in place.
        }
        autoGeneration++
        if (String(code).length === 0) {
            autoActive = true
            autoHidden = true
            autoPhase = "Failed"
            autoMessage = "源代码为空，未提交。"
            return
        }
        autoActive = true
        autoSubmitTriggered = false
        autoFillStarted = false
        autoPendingLogin = false
        autoPreview = preview === true
        manualRecordView = false
        autoConfirmTicks = 0
        captchaProbeAttempts = 0
        autoFillRetries = 0
        languageRetries = 0
        fillVerifyRetries = 0
        fillRequestId++
        judgePolls = 0
        judgeDetailPolls = 0
        pageLoadRetries = 0
        autoProblemId = id
        autoProblemTitle = title || ""
        autoProblemDifficulty = (OJ.problemId === id) ? OJ.problemDifficulty : -1
        // Capture the KIDE account at submission creation.  A late result must
        // never be attributed to a different account after logout/switch.
        submissionKideUser = KideAccount.currentUser
        cloudRecordEligible = preview !== true
        acceptedRecorded = false
        terminalRecorded = false
        settlementDetailPolls = 0
        judgeDetailPolls = 0
        recordId = ""
        judgeStatus = ""
        scoreText = ""
        timeText = ""
        memoryText = ""
        languageText = ""
        codeLengthText = ""
        pointsText = ""
        sourceCode = code
        autoPhase = "CheckingSession"
        autoMessage = "正在检查洛谷登录会话…"

        if (!OJ.loggedIn) {
            autoHidden = false
            autoPendingLogin = true
            autoPhase = "NeedLogin"
            autoMessage = "登录会话不可用，请在内嵌官方页面重新登录。"
            openLogin()
            return
        }
        beginHiddenAuto()
    }

    function beginHiddenAuto() {
        if (!autoActive)
            return
        mode = "submit"
        problemId = autoProblemId
        pageVisible = false
        captchaOnly = false
        // Keep the native controller visible but position the whole dialog
        // far off-screen.  This reliably initializes WebView2 even when this is
        // the first page in the process, while the user sees no page.
        autoHidden = false
        autoPhase = "OpeningOfficialPage"
        autoMessage = "后台打开洛谷官方提交页…"
        openPageTimer.start()
        root.opacity = 0
        root.modal = false
        root.x = -10000
        root.y = -10000
        root.open()
        const targetUrl = baseProblemUrl + autoProblemId
        // A second submission can reuse a WebView2 that is already on this
        // exact URL.  Assigning the same QUrl is a no-op and would leave the
        // card at OpeningOfficialPage forever; force a fresh navigation.
        if (String(web.currentUrl).indexOf(targetUrl) >= 0)
            web.reload()
        else
            web.navigateTo(targetUrl)
    }

    function inspectRecord(id) {
        if (!id || String(id).length === 0)
            return
        autoActive = true
        autoPreview = true
        autoSubmitTriggered = true
        manualRecordView = true
        pageVisible = true
        autoProblemId = "P1001"
        autoProblemTitle = "A+B Problem"
        autoProblemDifficulty = -1
        submissionKideUser = ""
        cloudRecordEligible = false
        acceptedRecorded = false
        terminalRecorded = false
        settlementDetailPolls = 0
        autoPhase = "WaitingForJudge"
        autoMessage = "正在后台读取官方记录 R" + id + "…"
        recordId = ""
        judgeStatus = ""
        scoreText = ""
        timeText = ""
        memoryText = ""
        languageText = ""
        codeLengthText = ""
        pointsText = ""
        root.opacity = 1
        root.modal = true
        root.x = parent ? Math.round((parent.width - width) / 2) : 0
        root.y = parent ? Math.round((parent.height - height) / 2) : 0
        root.open()
        web.url = "https://www.luogu.com.cn/record/" + id
        raiseTimer.restart()
    }

    function previewResult(id) {
        if (autoActive || !id || String(id).length === 0)
            return
        autoActive = true
        autoHidden = false
        autoPreview = true
        autoSubmitTriggered = true
        autoFillStarted = true
        manualRecordView = false
        autoProblemId = "P1001"
        autoProblemTitle = "A+B Problem"
        autoProblemDifficulty = -1
        submissionKideUser = ""
        cloudRecordEligible = false
        acceptedRecorded = false
        terminalRecorded = false
        settlementDetailPolls = 0
        autoPhase = "WaitingForJudge"
        autoMessage = "正在后台读取官方记录 R" + id + "…"
        recordId = ""
        judgeStatus = ""
        scoreText = ""
        timeText = ""
        memoryText = ""
        languageText = ""
        codeLengthText = ""
        pointsText = ""
        // Diagnostic result-reading path: initialize the WebView2 visibly
        // (first load in the process), then immediately hide it as soon as the
        // real record URL and fields are known.  This path never submits.
        root.opacity = 1
        root.modal = false
        root.x = parent ? Math.round((parent.width - width) / 2) : 0
        root.y = parent ? Math.round((parent.height - height) / 2) : 0
        root.open()
        raiseTimer.restart()
        web.url = "https://www.luogu.com.cn/record/" + id
    }

    function showCaptchaOnly() {
        autoHidden = false
        captchaOnly = true
        pageVisible = true
        autoPhase = "CaptchaDisplayed"
        autoMessage = "请在官方验证码区域输入，其余网页区域已隐藏。"
        captchaProbeTimer.stop()
        autoConfirmTimer.stop()
        captchaResyncTimer.stop()
        root.opacity = 1
        root.modal = true
        root.x = parent ? Math.round((parent.width - width) / 2) : 0
        root.y = parent ? Math.round((parent.height - height) / 2) : 0
        root.open()
        showPageTicks = 0
        showPageTimer.restart()
        captchaCssTicks = 0
        captchaCssTimer.restart()
    }

    function applyCaptchaOnlyCss() {
        web.runJavaScript(
            "(function(){" +
            "const vis=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "let input=Array.from(document.querySelectorAll('input')).find(function(i){return (((i.placeholder||'')+(i.name||'')+(i.id||'')).indexOf('验证码')>=0);});" +
            "let t=document.querySelector('.swal2-popup');" +
            "if(!t&&input){t=input;for(let k=0;k<7&&t;k++){if(t.querySelector&&t.querySelector('button'))break;t=t.parentElement;}}" +
            "if(!t) return 'no-target';" +
            "document.documentElement.style.background='#15181e';" +
            "document.body.style.background='#15181e';" +
            "document.body.style.overflow='hidden';" +
            "document.querySelectorAll('body *').forEach(function(e){e.style.visibility='hidden';});" +
            "let n=t;while(n&&n!==document.body){n.style.visibility='visible';n.style.background='transparent';n=n.parentElement;}" +
            "document.body.style.visibility='visible';" +
            "t.querySelectorAll('*').forEach(function(e){e.style.visibility='visible';});" +
            "t.style.visibility='visible';t.style.position='fixed';t.style.left='50%';t.style.top='50%';" +
            "t.style.transform='translate(-50%,-50%)';t.style.width='min(560px,92vw)';t.style.maxHeight='92vh';" +
            "t.style.margin='0';t.style.zIndex='2147483647';t.style.opacity='1';" +
            "if(input){try{input.focus();}catch(e){}}" +
            "return 'ok';" +
            "})()",
            function(result) {
                if (String(root.decodedResult(result)) === "ok")
                    captchaCssTimer.stop()
            })
    }

    function releaseNativeFocus() {
        web.releaseNativeFocus()
    }

    function showCurrentPage() {
        // Set this before opening so Main.qml hides the ProblemSheet/native
        // problem WebView2 immediately, not one event-loop turn later.
        pageVisible = true
        autoHidden = false
        root.opacity = 1
        root.modal = true
        root.x = parent ? Math.round((parent.width - width) / 2) : 0
        root.y = parent ? Math.round((parent.height - height) / 2) : 0
        root.open()
        // The first show after a hidden CAPTCHA flow can find the native host
        // still hidden.  Reconcile visibility/bounds several times while Qt
        // finishes the popup layout, then raise the HWND above all siblings.
        showPageTicks = 0
        showPageTimer.restart()
        raiseTimer.restart()
    }

    function showRecordVisible(id) {
        if (!id || String(id).length === 0)
            return
        pageVisible = true
        manualRecordView = true
        autoHidden = false
        root.opacity = 1
        root.modal = true
        root.x = parent ? Math.round((parent.width - width) / 2) : 0
        root.y = parent ? Math.round((parent.height - height) / 2) : 0
        root.open()
        web.url = "https://www.luogu.com.cn/record/" + id
        raiseTimer.restart()
    }

    function autoTriggerSubmit() {
        if (!autoActive || autoSubmitTriggered)
            return
        const generation = autoGeneration
        autoSubmitTriggered = true
        autoPhase = "TriggeringSubmit"
        autoMessage = "代码已核对，正在触发洛谷官方提交…"
        autoConfirmTicks = 0
        captchaActive = false
        captchaVerifying = false
        captchaTaskId++
        autoConfirmTimer.start()
        captchaProbeTimer.start()
        web.runJavaScript(
            "(function(){" +
            "const visible=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "if (location.hostname !== 'www.luogu.com.cn' && location.hostname !== 'luogu.com.cn') return 'bad-host';" +
            "const button=Array.from(document.querySelectorAll('button')).find(function(b){" +
            " return visible(b) && b.textContent.trim()==='提交评测';" +
            "});" +
            "if (!button) return 'no-button';" +
            "if (button.disabled) return 'disabled';" +
            "button.click();" +
            "return 'clicked';" +
            "})()",
            function(result) {
                if (generation !== root.autoGeneration)
                    return
                const kind = String(root.decodedResult(result))
                if (kind !== "clicked") {
                    root.autoPhase = "ManualRequired"
                    root.autoMessage = kind === "no-button" || kind === "disabled"
                        ? "洛谷提交按钮当前不可用，已停止自动提交；请检查官方页面。"
                        : "未能安全触发洛谷提交，已停止自动提交。"
                    autoConfirmTimer.stop()
                    return
                }
                root.autoPhase = "AwaitingConfirmation"
                root.autoMessage = "已向洛谷请求提交，等待服务器确认记录…"
            })
    }

    function probeCaptcha(force) {
        if (!autoActive || autoSubmitTriggered === false
                || (captchaActive && force !== true))
            return
        web.runJavaScript(
            "(function(){" +
            "const vis=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "const docs=[document];Array.from(document.querySelectorAll('iframe')).forEach(function(f){try{if(f.contentDocument)docs.push(f.contentDocument);}catch(e){}});" +
            "let inputs=[];docs.forEach(function(d){Array.from(d.querySelectorAll('input')).forEach(function(i){if((((i.placeholder||'')+(i.name||'')+(i.id||'')).indexOf('验证码')>=0))inputs.push(i);});});" +
            "let input=inputs[0]||null, p=null;" +
            "if(input){p=input;for(let k=0;k<7&&p;k++){if(p.querySelector&&(p.querySelector('img')||p.querySelector('canvas')))break;p=p.parentElement;}}" +
            "if(!p){let nodes=[];docs.forEach(function(d){nodes=nodes.concat(Array.from(d.querySelectorAll('div,dialog,section')).filter(function(e){return vis(e)&&e.innerText&&e.innerText.indexOf('验证码')>=0&&e.innerText.length<900;}));});p=nodes.sort(function(a,b){return a.innerText.length-b.innerText.length;})[0]||null;if(p)input=p.querySelector('input');}" +
            "const bodyText=document.body?document.body.innerText.slice(0,1800):'';" +
            "if(!p) return JSON.stringify({found:false,reason:'no-captcha-container',docCount:docs.length,inputCount:inputs.length,body:bodyText});" +
            "const img=Array.from(p.querySelectorAll('img')).find(function(e){return vis(e);});" +
            "const canvas=Array.from(p.querySelectorAll('canvas')).find(function(e){return vis(e)&&e.width>5&&e.height>5;});" +
            "let data='';" +
            "if(img&&img.complete&&img.naturalWidth>0){try{const c=(p.ownerDocument||document).createElement('canvas');c.width=img.naturalWidth;c.height=img.naturalHeight;const x=c.getContext('2d');x.drawImage(img,0,0);data=c.toDataURL('image/png');}catch(e){}}" +
            "if(!data&&canvas){try{data=canvas.toDataURL('image/png');}catch(e){}}" +
            "if(!data&&!img&&!canvas){const bg=Array.from(p.querySelectorAll('div,span')).map(function(e){return getComputedStyle(e).backgroundImage;}).find(function(s){return /^url\\(/.test(s||'');});if(bg){const m=bg.match(/url\\([\"']?([^\"')]+)/);if(m){const u=m[1];if(/^data:image\\//i.test(u))data=u;else if(/^https?:/i.test(u)){try{const xhr=new XMLHttpRequest();xhr.open('GET',u,false);xhr.responseType='arraybuffer';xhr.send();if(xhr.status>=200&&xhr.status<300){const bytes=new Uint8Array(xhr.response);let binary='';for(let i=0;i<bytes.length;i++)binary+=String.fromCharCode(bytes[i]);data='data:image/png;base64,'+btoa(binary);}}catch(e){}}}}}" +
            "if(!data&&img&&/^data:image\\//i.test(img.src))data=img.src;" +
            "if(!data&&img&&/^https?:/i.test(img.src)){try{const xhr=new XMLHttpRequest();xhr.open('GET',img.src,false);xhr.responseType='arraybuffer';xhr.send();if(xhr.status>=200&&xhr.status<300){const bytes=new Uint8Array(xhr.response);let binary='';for(let i=0;i<bytes.length;i++)binary+=String.fromCharCode(bytes[i]);data='data:image/png;base64,'+btoa(binary);}}catch(e){}}" +
            "return JSON.stringify({found:true,data:data,reason:data?'':'image-fetch',hasInput:!!input,hasImg:!!img,hasCanvas:!!canvas,body:bodyText});" +
            "})()",
            function(result) {
                if (!root.autoActive || root.captchaActive)
                    return
                let info = root.decodedResult(result)
                if (typeof info === "string") {
                    try { info = JSON.parse(info) } catch (e) { info = {} }
                }
                if (!info || !info.found) {
                    return
                }
                if (info.data && info.data.length > 0) {
                    root.captchaProbeAttempts = 0
                    root.captchaActive = true
                    root.captchaVerifying = false
                    captchaProbeTimer.stop()
                    autoConfirmTimer.stop()
                    root.autoPhase = "CaptchaRequired"
                    root.autoMessage = "洛谷要求图片验证码，请在原生窗口输入。"
                    // The native CAPTCHA window is the only visible UI.
                    root.autoHidden = true
                    root.pageVisible = false
                    root.opacity = 0
                    root.modal = false
                    root.x = -10000
                    root.y = -10000
                    root.captchaImageReady(info.data)
                } else {
                    // The SweetAlert2 popup can appear a few frames before its
                    // image has finished loading.  Do not abandon extraction on
                    // the first probe; keep polling for a bounded period.
                    root.captchaProbeAttempts++
                    if (root.captchaProbeAttempts >= 24) {
                        // Image extraction did not get the CAPTCHA.  Fall back
                        // to the official form in a compact, CSS-masked window
                        // instead of showing the whole Luogu page.
                        captchaProbeTimer.stop()
                        root.showCaptchaOnly()
                    }
                }
            })
    }

    function submitCaptchaAnswer(answer) {
        if (!captchaActive || captchaVerifying || answer.length === 0) {
            // Never leave the dialog stuck on "verifying" without a signal:
            // the previous task can have expired between focus and click.
            root.captchaVerifying = false
            root.captchaVerifyTimer.stop()
            root.captchaVerifyFailed("当前验证码任务已失效，请重新获取验证码后重试。")
            return
        }
        captchaVerifying = true
        captchaResyncTimer.stop()
        autoPhase = "CaptchaVerifying"
        autoMessage = "正在回填验证码并等待洛谷确认…"
        const answerJson = jsString(answer)
        web.runJavaScript(
            "(function(){" +
            "const vis=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "const inputs=Array.from(document.querySelectorAll('input')).filter(function(i){return vis(i)&&(((i.placeholder||'')+(i.name||'')+(i.id||'')).indexOf('验证码')>=0);});" +
            "let input=inputs[0]||null,p=null;" +
            "if(input){p=input;for(let k=0;k<6&&p;k++){if(p.querySelector&&(p.querySelector('button')||p.querySelector('.swal2-confirm')))break;p=p.parentElement;}}" +
            "if(!p){p=Array.from(document.querySelectorAll('.swal2-popup')).find(function(e){return vis(e)&&e.innerText.indexOf('验证码')>=0;})||null;if(p)input=p.querySelector('input');}" +
            "if(!p) return 'no-dialog';" +
            "if(!input) return 'no-input';" +
            "const setter=Object.getOwnPropertyDescriptor(HTMLInputElement.prototype,'value').set;" +
            "setter.call(input," + answerJson + ");" +
            "input.dispatchEvent(new Event('input',{bubbles:true}));" +
            "input.dispatchEvent(new Event('change',{bubbles:true}));" +
            "const button=Array.from(p.querySelectorAll('button')).find(function(b){return vis(b)&&(b.classList.contains('swal2-confirm')||/提交|确认/.test(b.textContent.trim()));});" +
            "if(!button) return 'no-button';" +
            "if(button.disabled) return 'disabled';" +
            "button.click();return 'clicked';" +
            "})()",
            function(result) {
                const kind = String(root.decodedResult(result))
                root.captchaVerifyTicks = 0
                if (kind !== "clicked") {
                    root.captchaVerifying = false
                    root.autoPhase = "CaptchaReady"
                    root.autoMessage = "验证码回填失败，请刷新验证码后重试。"
                    root.captchaVerifyFailed("未能安全回填验证码，请刷新后重试。")
                    return
                }
                captchaVerifyTimer.start()
            })
    }

    function refreshCaptcha() {
        if (!captchaActive || captchaVerifying)
            return
        captchaVerifyTimer.stop()
        captchaResyncTimer.stop()
        captchaActive = false
        captchaProbeAttempts = 0
        autoPhase = "CaptchaLoading"
        autoMessage = "正在刷新官方验证码…"
        web.runJavaScript(
            "(function(){" +
            "const vis=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "const inputs=Array.from(document.querySelectorAll('input')).filter(function(i){return vis(i)&&(((i.placeholder||'')+(i.name||'')+(i.id||'')).indexOf('验证码')>=0);});" +
            "let p=null;if(inputs[0]){p=inputs[0];for(let k=0;k<6&&p;k++){if(p.querySelector&&p.querySelector('a,button,span'))break;p=p.parentElement;}}" +
            "if(!p)p=Array.from(document.querySelectorAll('.swal2-popup')).find(function(e){return vis(e)&&e.innerText.indexOf('验证码')>=0;})||null;" +
            "if(!p) return 'no-dialog';" +
            "const e=Array.from(p.querySelectorAll('a,button,span,div')).find(function(n){return /\u770b\u4e0d\u6e05|\u6362\u4e00\u5f20|\u5237\u65b0/.test(n.textContent||'');});" +
            "if(!e) return 'no-refresh';e.click();return 'clicked';" +
            "})()",
            function() {
                captchaRefreshTimer.start()
            })
    }

    function resyncCaptchaImage() {
        // The official page may replace its CAPTCHA image after a rejected
        // answer.  Re-read the live image without clicking refresh, so the
        // dialog never keeps showing the previous code.
        if (!autoActive || !captchaActive)
            return
        captchaProbeAttempts = 0
        captchaResyncTimer.restart()
    }

    function failCaptchaVerification(message) {
        if (!captchaActive)
            return
        captchaVerifying = false
        captchaVerifyTimer.stop()
        autoPhase = "CaptchaRejected"
        autoMessage = message
        captchaVerifyFailed(message)
    }

    function cancelCaptcha(forceReset) {
        const force = forceReset === true
        if (!captchaActive && !force)
            return
        if (force) {
            // The user explicitly dismissed a failed CAPTCHA.  Drop every
            // remnant of that submission attempt so the next click on Submit
            // starts a fresh official flow instead of inheriting a dead task.
            autoActive = false
            autoSubmitTriggered = false
            autoFillStarted = false
            autoPreview = false
            autoPendingLogin = false
            autoGeneration++
            captchaTaskId++
            autoPhase = "Cancelled"
            autoMessage = "已关闭验证码窗口，可以重新发起提交。"
            autoConfirmTimer.stop()
            judgePollTimer.stop()
            openPageTimer.stop()
            recordReloadTimer.stop()
            extractTimer.stop()
            fillTimer.stop()
            fillTimeoutTimer.stop()
            fillVerifyTimer.stop()
            languageTimer.stop()
            settlementDetailTimer.stop()
            autoTriggerTimer.stop()
            captchaProbeAttempts = 0
            captchaVerifyTicks = 0
            recordId = ""
        }
        captchaActive = false
        captchaVerifying = false
        captchaProbeTimer.stop()
        captchaVerifyTimer.stop()
        captchaRefreshTimer.stop()
        captchaResyncTimer.stop()
        autoHidden = true
        captchaOnly = false
        pageVisible = false
        opacity = 0
        modal = false
        x = -10000
        y = -10000
        if (!force) {
            if (autoSubmitTriggered) {
                autoPhase = "SubmissionUnconfirmed"
                autoMessage = "验证码已取消；验证码弹窗关闭，提交状态未确认。不会自动重复提交。"
            } else {
                autoPhase = "Cancelled"
                autoMessage = "已取消验证码交互。"
            }
        }
    }

    function finishCaptchaSuccess() {
        if (!captchaActive)
            return
        captchaActive = false
        captchaVerifying = false
        captchaProbeTimer.stop()
        captchaVerifyTimer.stop()
        captchaRefreshTimer.stop()
        captchaResyncTimer.stop()
        autoPhase = "WaitingForJudge"
        autoMessage = "验证码已通过，正在读取本次提交记录…"
        captchaVerified()
    }

    function jsString(value) {
        return JSON.stringify(value)
    }

    function decodedResult(value) {
        try {
            return JSON.parse(value)
        } catch (e) {
            return value
        }
    }

    function checkLogin() {
        if (root.probing)
            return
        root.probing = true
        statusText = "正在检查官方页面登录状态…"
        web.runJavaScript(
            "(function(){" +
            "try{" +
            " const visible = function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            " const login = document.querySelector('a[href*=\"/auth/login\"]');" +
            " if (login && visible(login)) return '';" +
            // Luogu's logged-in header has several /user/ links.  The first is
            // /user/notification and has no text, so iterate all profile links
            // and require the numeric /user/<uid> target plus visible text.
            " const links = Array.from(document.querySelectorAll('a[href]'));" +
            " const menuLabels = /^(个人中心|用户设置|练习情况|我的题库|收藏夹|通知|主页|个人主页|退出登录|登录|注册)$/;" +
            " const candidates = [];" +
            " for (const e of links) {" +
            "  const href = e.getAttribute('href') || '';" +
            "  const match = href.match(/^\\/user\\/([0-9]+)$/);" +
            "  if (!match || !visible(e)) continue;" +
            "  const t = (e.getAttribute('data-user-name') || e.textContent || '').trim();" +
            "  if (t && !menuLabels.test(t)) candidates.push({e:e, t:t, uid:match[1]});" +
            " }" +
            // Prefer Luogu's colored username link over generic profile-menu
            // anchors such as the "个人中心" dropdown entry.
            " const colored = candidates.find(function(c){ return /(^|\\s)lg-fg-/.test(c.e.className || '') || c.e.target === '_blank'; });" +
            " if (colored) return JSON.stringify({user:colored.t, uid:colored.uid});" +
            " if (candidates.length > 0) return JSON.stringify({user:candidates[0].t, uid:candidates[0].uid});" +
            " const named = document.querySelector('.user-name, [data-user-name]');" +
            " if (named) { const t = (named.getAttribute('data-user-name') || named.textContent || '').trim();" +
            "  if (t && !menuLabels.test(t)) return JSON.stringify({user:t, uid:''}); }" +
            " return '';" +
            "}catch(e){return '';}})()",
            function(result) {
                root.probing = false
                const raw = String(result || "").trim()
                let user = ""
                let uid = ""
                try {
                    let parsed = JSON.parse(raw)
                    // WebView2 may hand back a JSON-encoded string rather than
                    // a JSON object, so decode once more when necessary.
                    if (typeof parsed === "string")
                        parsed = JSON.parse(parsed)
                    user = String(parsed.user || "").trim()
                    uid = String(parsed.uid || "").trim()
                } catch (e) {
                    // Preserve compatibility with an older page layout that
                    // only exposed the visible username.  The sync action will
                    // require a fresh login to establish the numeric UID.
                    user = raw
                }
                if (user.length > 0) {
                    // Ignore a late ExecuteScript result after the dialog was
                    // closed or a newer auth operation (logout/relogin) took
                    // over.  Without this, a cancelled login can silently
                    // restore LoggedIn after its window is gone.
                    if (!root.opened || root.logoutActive
                            || OJ.authStateName !== "loggingIn") {
                        loginProbeTimer.stop()
                        return
                    }
                    if (uid.length === 0) {
                        // A username without a numeric /user/<uid> is not enough
                        // for K-star identity binding.  Keep the native login
                        // page open and keep polling; closing here was causing
                        // the dialog to vanish on the first page interaction.
                        root.statusText = "已检测到洛谷账号，正在等待页面提供 UID…"
                        if (!loginProbeTimer.active)
                            loginProbeTimer.start()
                        return
                    }
                    loginProbeTimer.stop()
                    if (root.requireSessionCookiesOnLogin) {
                        // Keep this WebView2 open until the new session Cookie
                        // is read.  Closing first can destroy the host before
                        // the async cookie callback, leaving K-star sync stuck
                        // in waitingForLogin.
                        root.pendingLoginUid = uid
                        root.pendingLoginUser = user
                        // Tell K-star that a real login was detected before the
                        // OJ token-based confirmation runs.  Continuation then
                        // does not depend on that secondary confirmation.
                        root.loginDetected(uid)
                        OJ.confirmLoginWithUid(user, uid)
                        root.statusText = "已确认登录，正在读取新会话…"
                        // Let the login redirect's Set-Cookie settle before
                        // reading the profile cookie jar.
                        loginCookieDelayTimer.start()
                        return
                    }
                    OJ.confirmLoginWithUid(user, uid)
                    root.statusText = "已确认登录：" + user
                    if (root.autoPendingLogin) {
                        root.autoPendingLogin = false
                        root.beginHiddenAuto()
                    } else {
                        root.close()
                    }
                } else {
                    root.statusText = "登录状态未确认：请完成官方页面登录/验证码后重试。"
                    if (root.opened && !OJ.loggedIn && !loginProbeTimer.active)
                        loginProbeTimer.start()
                    if (root.autoPendingLogin)
                        root.autoMessage = "登录状态未确认，自动提交已暂停。"
                }
            })
    }

    function meaningfulCode(text) {
        return String(text || "").replace(/\r/g, "").split("\n")
            .map(function(line) { return line.trim() })
            .filter(function(line) { return line.length > 0 })
            .join("\n")
    }

    function autoFillCode() {
        if (mode !== "submit" || sourceCode.length === 0)
            return
        if (root.autoActive && root.autoFillStarted)
            return
        if (root.autoActive)
            root.autoFillStarted = true
        if (root.autoActive) {
            root.autoPhase = "WaitingForEditor"
            root.autoMessage = "正在等待洛谷提交编辑器…"
        }
        fillTimer.stop()
        languageTimer.stop()
        statusText = "正在官方页面打开提交编辑器…"
        // Luogu's submit editor is a CodeMirror 6 contenteditable that only
        // exists after clicking the "提交答案" tab.  Click that tab first,
        // never the final submit button.
        web.runJavaScript(
            "(function(){" +
            "const visible=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "const editors=Array.from(document.querySelectorAll('.cm-content')).filter(visible);" +
            "if (editors.length > 0) return 'editor';" +
            "const tab=Array.from(document.querySelectorAll('span.entry')).find(function(e){" +
            " return e.textContent.trim()==='提交答案' && visible(e);" +
            "});" +
            "if (tab) { tab.click(); return 'opened'; }" +
            "return 'none';" +
            "})()",
            function(result) {
                const kind = String(root.decodedResult(result))
                if (kind === "editor") {
                    root.selectLanguage()
                } else if (kind === "opened") {
                    root.statusText = "已打开官方提交编辑器，等待加载…"
                    if (root.autoActive)
                        root.autoMessage = "已打开提交编辑器，等待 CodeMirror 初始化…"
                    fillTimer.start()
                } else {
                    fillTimeoutTimer.stop()
                    OJ.copyToClipboard(root.sourceCode)
                    root.statusText = "未找到官方提交编辑器，代码已复制；请手动粘贴并提交。"
                    if (root.autoActive) {
                        root.autoPhase = "ManualRequired"
                        root.autoMessage = "未找到洛谷提交编辑器，代码已复制；自动提交已停止。"
                    }
                }
            })
    }

    function selectLanguage() {
        if (root.autoActive)
            root.autoMessage = "正在选择 C++17 语言…"
        web.runJavaScript(
            "(function(){" +
            "const visible=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "const editors=Array.from(document.querySelectorAll('.cm-content')).filter(visible);" +
            "if (editors.length === 0) return 'no-editor';" +
            "const combo=document.querySelector('.combo-wrapper.lang-select .text');" +
            "const current=combo ? combo.textContent.trim() : '';" +
            "if (combo && !/C\\+\\+17/.test(current)) { combo.click(); return 'opened:' + current; }" +
            "return 'already:' + current;" +
            "})()",
            function(result) {
                const kind = String(root.decodedResult(result))
                if (kind.indexOf("no-editor") === 0) {
                    fillTimeoutTimer.stop()
                    OJ.copyToClipboard(root.sourceCode)
                    root.statusText = "提交编辑器尚未出现，代码已复制；请重试或手动粘贴。"
                    if (root.autoActive) {
                        root.autoPhase = "ManualRequired"
                        root.autoMessage = "提交编辑器尚未出现，代码已复制；自动提交已停止。"
                    }
                    return
                }
                if (kind.indexOf("opened:") === 0)
                    root.statusText = "正在选择 C++17…"
                languageTimer.start()
            })
    }

    function finishFillSuccess() {
        fillTimeoutTimer.stop()
        statusText = "代码已填入官方编辑器（C++17）；请核对后由你点击“提交评测”。"
        if (root.autoActive && !root.autoSubmitTriggered) {
            if (root.autoPreview) {
                root.autoPhase = "PreviewReady"
                root.autoMessage = "后台页面已填入代码并选择 C++17；预览模式未提交。"
                return
            }
            root.autoPhase = "VerifyingSubmission"
            root.autoMessage = "代码与语言校验通过，准备提交…"
            autoTriggerTimer.start()
        }
    }

    function verifyFilledCode() {
        if (!root.opened || root.mode !== "submit" || !root.autoActive)
            return
        const requestId = root.fillRequestId
        web.runJavaScript(
            "(function(){" +
            "const vis=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "const editor=Array.from(document.querySelectorAll('.cm-content')).find(vis);" +
            "if(!editor) return JSON.stringify({kind:'no-editor'});" +
            "const view=editor.cmTile && editor.cmTile.view;" +
            "const code=view && view.state && view.state.doc ? view.state.doc.toString() : editor.innerText;" +
            "const lang=document.querySelector('.combo-wrapper.lang-select .text');" +
            "return JSON.stringify({kind:'ok',language:lang?lang.textContent.trim():'',code:code});" +
            "})()",
            function(result) {
                if (requestId !== root.fillRequestId)
                    return
                let info = root.decodedResult(result)
                if (typeof info === "string") {
                    try { info = JSON.parse(info) } catch (e) { info = {} }
                }
                if (!info || info.kind === "no-editor") {
                    if (root.autoFillRetries++ < 2) {
                        root.autoMessage = "编辑器状态同步超时，正在重试…"
                        root.fillEditor()
                    } else {
                        OJ.copyToClipboard(root.sourceCode)
                        root.autoPhase = "ManualRequired"
                        root.autoMessage = "提交编辑器未就绪，代码已复制；自动提交已停止。"
                    }
                    return
                }
                if (!/C\+\+17/.test(info.language)) {
                    if (root.languageRetries++ < 3) {
                        root.autoMessage = "C++17 选择尚未生效，正在重试…"
                        root.fillEditor()
                    } else {
                        OJ.copyToClipboard(root.sourceCode)
                        root.autoPhase = "ManualRequired"
                        root.autoMessage = "C++17 语言选择失败，代码已复制；自动提交已停止。"
                    }
                    return
                }
                if (root.meaningfulCode(info.code) !== root.meaningfulCode(root.sourceCode)) {
                    if (root.fillVerifyRetries++ < 2) {
                        root.autoMessage = "编辑器内容尚未同步，正在重新填入…"
                        root.fillEditor()
                    } else {
                        OJ.copyToClipboard(root.sourceCode)
                        root.autoPhase = "ManualRequired"
                        root.autoMessage = "代码与编辑器内容不一致，代码已复制；自动提交已停止。"
                    }
                    return
                }
                root.finishFillSuccess()
            })
    }

    function fillEditor() {
        if (root.autoActive)
            root.autoMessage = "正在填入代码并校验页面内容…"
        fillTimeoutTimer.stop()
        fillTimeoutTimer.start()
        const requestId = ++root.fillRequestId
        const code = jsString(sourceCode)
        const script = "(function(){" +
            "const code=" + code + ";" +
            "const visible=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
            "const option=Array.from(document.querySelectorAll('li')).find(function(e){" +
            " return e.textContent.trim()==='C++17' && visible(e);" +
            "});" +
            "if (option) option.click();" +
            "const editor=Array.from(document.querySelectorAll('.cm-content')).find(visible);" +
            "if (!editor) return 'no-editor';" +
            // CodeMirror only renders the visible viewport into the DOM.
            // selectAll/insertText therefore drops the lines outside that
            // viewport (P1223 lost its first half).  Replace the document
            // through the CodeMirror view when available, and keep the DOM
            // fallback for older editors.
            "const view=editor.cmTile && editor.cmTile.view;" +
            "if (view && view.state && view.dispatch) {" +
            " view.dispatch({changes:{from:0,to:view.state.doc.length,insert:code}});" +
            " return 'inserted';" +
            "}" +
            "editor.focus();" +
            "document.execCommand('selectAll');" +
            "document.execCommand('delete');" +
            "document.execCommand('insertText', false, code);" +
            "return 'inserted';" +
            "})()"
        web.runJavaScript(script, function(result) {
            if (requestId !== root.fillRequestId)
                return
            const kind = String(root.decodedResult(result))
            if (kind === "inserted") {
                root.autoMessage = "代码已写入，等待 CodeMirror 状态同步…"
                fillVerifyTimer.start()
                return
            }
            fillTimeoutTimer.stop()
            OJ.copyToClipboard(root.sourceCode)
            if (kind.indexOf("bad-language:") === 0)
                root.statusText = "语言校验未通过（" + kind.substring(13)
                    + "），代码已复制；请手动选择 C++17 并粘贴。"
            else if (kind === "mismatch")
                root.statusText = "代码已填入，但页面内容与快照不一致；代码已复制，请人工核对。"
            else
                root.statusText = "自动填写失败，代码已复制；请在官方提交编辑器手动粘贴。"
            if (root.autoActive) {
                root.autoPhase = "ManualRequired"
                root.autoMessage = root.autoProblemId + " 提交编辑器校验失败，代码已复制；自动提交已停止，请手动处理。"
            }
        })
    }

    function recordTerminalIfEligible() {
        if (terminalRecorded || !autoActive || autoPreview
                || !cloudRecordEligible)
            return
        if (recordId.length === 0 || autoProblemId.length === 0
                || judgeStatus.length === 0)
            return
        if (/^(Waiting|Judging|Pending|Compiling|Running|Queuing|Queueing|Testing)$/i.test(judgeStatus))
            return
        terminalRecorded = true
        AcSettlement.noteTerminalSubmission(
                    "luogu", autoProblemId, recordId, judgeStatus, true,
                    KideAccount.currentUser, OJ.loggedInUid)
    }

    function recordAcceptedIfEligible() {
        if (acceptedRecorded)
            return
        if (String(judgeStatus).toLowerCase() !== "accepted")
            return
        if (recordId.length === 0 || autoProblemId.length === 0)
            return
        if (!terminalRecorded)
            recordTerminalIfEligible()
        acceptedRecorded = true
        // Cloud persistence remains gated exactly as before.  The visual
        // reward is not: a terminal AC in this submission context is enough.
        if (cloudRecordEligible && submissionKideUser.length > 0
                && KideAccount.loggedIn
                && KideAccount.currentUser === submissionKideUser) {
            acceptedSubmission("luogu", autoProblemId, recordId,
                              autoProblemDifficulty, submissionKideUser)
        }
        // The settlement store is begun by Main only after the AC has passed
        // its existing current-problem/dedup checks.  This signal carries the
        // already-read record fields; missing fields remain empty.
        acceptedReward("luogu", autoProblemId, recordId, autoProblemDifficulty,
                       timeText, memoryText, codeLengthText)
    }

    function updateRecordFromUrl() {
        const match = String(web.currentUrl).match(/\/record\/([0-9]+)/)
        recordId = match ? match[1] : ""
        if (recordId.length > 0) {
            statusText = "已进入官方评测记录页，正在读取真实字段…"
            autoConfirmTimer.stop()
            if (root.autoActive) {
                if (root.captchaActive)
                    root.finishCaptchaSuccess()
                // The normal flow never needs to show the record page.  After
                // verification the page may have been visible; return to the
                // native result card as soon as the real record is known.
                if (!root.manualRecordView) {
                    root.autoHidden = true
                    root.pageVisible = false
                    root.captchaOnly = false
                    root.opacity = 0
                    root.modal = false
                    root.x = -10000
                    root.y = -10000
                }
                root.autoPhase = "WaitingForJudge"
                root.autoMessage = "洛谷已接收代码，正在读取评测记录 R" + root.recordId + "…"
            }
            extractAttempts = 0
            extractTimer.restart()
        }
    }

    function extractRecord() {
        if (root.recordId.length === 0)
            return
        const generation = root.autoGeneration
        if (root.extractAttempts++ > 6) {
            if (root.autoActive) {
                // The record page may still be rendering.  Keep the control
                // in its existing judging state; do not invent an error.
                root.autoMessage = "官方记录仍在加载，继续等待评测结果…"
                root.extractAttempts = 0
            }
            return
        }
        web.runJavaScript(
            "(function(){" +
            "const text = document.body ? document.body.innerText : '';" +
            "const id = (location.pathname.match(/\\/record\\/([0-9]+)/) || [])[1] || '';" +
            "const pick = function(re){ const m = text.match(re); return m ? m[1] : ''; };" +
            // The visible record page shows only the aggregate status
            // "Unaccepted" for several failures.  Read the same-origin record
            // JSON as a stronger source; testCases carry the real per-point
            // status (WA/TLE/MLE/RE/...).  If the read fails, keep using the
            // visible text fallback below.
            "let apiStatus = ''; let apiScore = '';" +
            "try {" +
            " if (id.length > 0) {" +
            "  const xhr = new XMLHttpRequest();" +
            "  xhr.open('GET', '/record/' + id + '?_contentOnly=1', false);" +
            "  xhr.withCredentials = true;" +
            "  xhr.send(null);" +
            "  if (xhr.status === 200) {" +
            "   const payload = JSON.parse(xhr.responseText);" +
            "   const record = (payload && payload.currentData && payload.currentData.record) || {};" +
            "   const names = {0:'Waiting',1:'Judging',2:'Compile Error',3:'Output Limit Exceeded',4:'Memory Limit Exceeded',5:'Time Limit Exceeded',6:'Wrong Answer',7:'Runtime Error',11:'Unknown Error',12:'Accepted',14:'Unaccepted',21:'Hack Success',22:'Hack Failure',23:'Hack Skipped'};" +
            "   let code = Number(record.status);" +
            "   if (code === 14) {" +
            "    const detail = record.detail || {};" +
            "    const judge = detail.judgeResult || {};" +
            "    const subtasks = judge.subtasks || [];" +
            "    let specific = 0;" +
            "    for (let si = 0; si < subtasks.length && !specific; ++si) {" +
            "     const cases = (subtasks[si] && subtasks[si].testCases) || [];" +
            "     for (let ci = 0; ci < cases.length; ++ci) {" +
            "      const pointStatus = Number(cases[ci].status);" +
            "      if (pointStatus !== 12 && pointStatus !== 0 && pointStatus !== 1) {" +
            "       specific = pointStatus; break;" +
            "      }" +
            "     }" +
            "    }" +
            "    if (specific) code = specific;" +
            "   }" +
            "   apiStatus = names[code] || '';" +
            "   if (record.score !== undefined && record.score !== null) apiScore = String(record.score);" +
            "  }" +
            " }" +
            "} catch (e) {}" +
            // Prefer a specific failure over Luogu's generic "Unaccepted"
            // summary.  Otherwise a Wrong Answer record was projected as UKE.
            "const specificStatus = pick(/\\b(Wrong Answer|Time Limit Exceeded|Memory Limit Exceeded|Runtime Error|Compile Error|Output Limit Exceeded|System Error|Skipped)\\b/i);" +
            "const summaryStatus = pick(/\\b(Accepted|Unaccepted|Partially Accepted|Judging|Waiting|Pending|Compiling|Running|Queuing|Testing|Unknown)\\b/i);" +
            "let status = (apiStatus && apiStatus !== 'Unaccepted') ? apiStatus : (specificStatus || summaryStatus || apiStatus);" +
            "if (!specificStatus) {" +
            " const cnSpecific = pick(/(答案错误|编译错误|运行错误|内存超限|输出超限|系统错误|超时)/);" +
            " if (cnSpecific) {" +
            "  const mapped = {'答案错误':'Wrong Answer','编译错误':'Compile Error','运行错误':'Runtime Error','超时':'Time Limit Exceeded','内存超限':'Memory Limit Exceeded','输出超限':'Output Limit Exceeded','系统错误':'System Error'};" +
            "  status = mapped[cnSpecific] || cnSpecific;" +
            " }" +
            "}" +
            "if (!status) {" +
            " const label = text.match(/(?:评测状态|状态)\\s*\\n?\\s*([^\\n]{2,40})/);" +
            " if (label) {" +
            "  const raw = label[1].trim();" +
            "  const mapped = {'通过':'Accepted','未通过':'Unaccepted','答案错误':'Wrong Answer','编译错误':'Compile Error','运行错误':'Runtime Error','超时':'Time Limit Exceeded','内存超限':'Memory Limit Exceeded','输出超限':'Output Limit Exceeded','系统错误':'System Error','评测中':'Judging','正在评测':'Judging','等待评测':'Waiting'};" +
            "  status = mapped[raw] || raw;" +
            " }" +
            "}" +
            "status = String(status || '').trim();" +
            "const score = apiScore || pick(/(?:评测分数|得分)\\s*\\n?\\s*([0-9]{1,3})/i) || pick(/([0-9]{1,3})\\s*(?:分|pts?)/i);" +
            "const time = pick(/([0-9]+)\\s*ms/i);" +
            "const memory = pick(/([0-9.]+)\\s*(KB|MB|GB)/i);" +
            "const memoryUnit = pick(/[0-9.]+\\s*(KB|MB|GB)/i);" +
            "const lang = pick(/(?:编程语言|语言)\\s*\\n?\\s*(C\\+\\+[0-9]+(?:\\s*O2)?)/i);" +
            "const codeLen = pick(/(?:代码长度)\\s*\\n?\\s*([0-9.]+\\s*[KMG]?B)/i);" +
            "const ids = Array.from(new Set(Array.from(text.matchAll(/#([0-9]+)/g)).map(function(m){return m[1];})));" +
            "const acCount = (text.match(/\\bAC\\b/g) || []).length;" +
            "const points = ids.length > 0 ? (ids.length + ' 个' + (acCount >= ids.length ? ' · AC' : '')) : '';" +
            "return JSON.stringify({id:id,status:status,score:score,time:time,memory:memory,memoryUnit:memoryUnit,language:lang,codeLength:codeLen,points:points,body:text});" +
            "})()",
            function(result) {
                if (generation !== root.autoGeneration || !root.autoActive)
                    return
                const raw = root.decodedResult(result)
                let data = raw
                if (typeof data === "string") {
                    try { data = JSON.parse(data) } catch (e) { data = {} }
                }
                if (!data || typeof data !== "object")
                    data = {}
                // The body fallback is label-anchored and tested in C++; it
                // only fills metrics the DOM regexes did not expose.
                if (data.body && String(data.body).length > 0) {
                    const fallback = AcSettlement.parseRecordMetrics(String(data.body))
                    if (fallback.time)
                        data.time = String(fallback.time).replace(/\s*(ms|s)$/i, "")
                    if (fallback.memory) {
                        data.memory = fallback.memory
                        data.memoryUnit = ""
                    }
                    if (fallback.codeLength)
                        data.codeLength = fallback.codeLength
                }
                root.recordId = data.id || root.recordId
                root.judgeStatus = data.status || root.judgeStatus || ""
                root.scoreText = data.score !== undefined && data.score !== ""
                    ? String(data.score) : (root.scoreText || "")
                root.timeText = data.time || root.timeText || ""
                root.memoryText = data.memory
                    ? data.memory + (data.memoryUnit || "")
                    : (root.memoryText || "")
                root.languageText = data.language || root.languageText || ""
                root.codeLengthText = data.codeLength || root.codeLengthText || ""
                root.pointsText = data.points || root.pointsText || ""
                if (root.recordId.length > 0)
                    AcSettlement.updateRecordDetails(root.recordId, root.timeText,
                                                     root.memoryText,
                                                     root.codeLengthText)
                if (root.judgeStatus.length > 0) {
                    root.statusText = "已读取官方评测结果：" + root.judgeStatus
                    extractTimer.stop()
                    if (root.autoActive) {
                        if (/^unaccepted$/i.test(root.judgeStatus)
                                && root.judgeDetailPolls < 6) {
                            // Luogu's aggregate "Unaccepted" is not a verdict:
                            // its testCases carry WA/TLE/MLE/RE/CE detail.  Do
                            // not project the generic summary while details are
                            // still loading.
                            root.judgeDetailPolls++
                            root.autoPhase = "WaitingForJudge"
                            root.autoMessage = "洛谷已返回总结果，正在读取具体失败项…"
                            root.extractAttempts = 0
                            judgePollTimer.restart()
                            return
                        }
                        root.judgeDetailPolls = 0
                        const finalStatus = !/^(Waiting|Judging|Pending|Compiling|Running|Queuing|Queueing|Testing)$/i.test(root.judgeStatus)
                        root.autoPhase = finalStatus ? "Finished" : "Judging"
                        root.autoMessage = finalStatus
                            ? "洛谷评测完成：" + root.judgeStatus
                            : "洛谷正在评测，记录 R" + root.recordId + "…"
                        if (finalStatus) {
                            judgePollTimer.stop()
                            root.recordTerminalIfEligible()
                            root.recordAcceptedIfEligible()
                            if (root.acceptedRecorded
                                    && (root.timeText.length === 0
                                        || root.memoryText.length === 0
                                        || root.codeLengthText.length === 0)
                                    && root.settlementDetailPolls < 6) {
                                root.settlementDetailPolls++
                                settlementDetailTimer.start()
                            } else {
                                settlementDetailTimer.stop()
                            }
                        } else {
                            judgePollTimer.restart()
                        }
                    }
                } else if (root.autoActive && root.recordId.length > 0) {
                    // The record page can be fully loaded while Luogu's status
                    // element is still rendering asynchronously.  Do not turn
                    // this into "Unknown" immediately; reload the record page
                    // and keep a bounded polling window.
                    if (root.judgePolls < 80) {
                        root.autoPhase = "WaitingForJudge"
                        root.autoMessage = "官方记录已打开，等待洛谷状态更新…"
                        judgePollTimer.start()
                    } else {
                        root.judgeStatus = "Unknown"
                        root.autoPhase = "Finished"
                        root.autoMessage = "官方记录已读取，但评测状态长时间未出现；请查看官方记录。"
                        judgePollTimer.stop()
                    }
                } else if (root.extractAttempts < 6) {
                    extractTimer.restart()
                } else {
                    root.statusText = "官方记录已打开，但评测状态未识别；请直接查看官方记录。"
                }
            })
    }

    modal: true
    // The hidden auto-submit page must not retain QML focus after its result
    // card appears; otherwise the code editor stops receiving keystrokes.
    focus: !autoHidden
    closePolicy: Popup.CloseOnEscape
    width: captchaOnly
           ? Math.min(620, parent ? parent.width - 20 : 600)
           : Math.min(1160, parent ? parent.width - 60 : 1100)
    height: captchaOnly
            ? Math.min(500, parent ? parent.height - 20 : 480)
            : Math.min(820, parent ? parent.height - 50 : 760)
    padding: 0
    parent: Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0

    onWidthChanged: recenterVisibleDialog()
    onHeightChanged: recenterVisibleDialog()

    Overlay.modal: Rectangle {
        color: root.autoHidden ? "transparent" : Qt.rgba(0, 0, 0, 0.55)
    }

    background: Rectangle {
        color: Theme.surface
        radius: Theme.radiusLarge
        border.width: 1
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: 0

        Rectangle {
            id: dialogHeader
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            visible: !root.captchaOnly
            color: Theme.chrome

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 12
                spacing: 8

                Rectangle {
                    width: 7
                    height: 7
                    radius: 3.5
                    color: OJ.loggedIn ? Theme.success : Theme.warning
                }
                Text {
                    text: root.mode === "login" ? "洛谷官方登录"
                                               : "洛谷提交 · " + root.problemId
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.fillWidth: true
                    text: root.statusText
                    color: Theme.textMuted
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
                ActionButton {
                    text: root.probing ? "检查中…" : "检查登录"
                    compact: true
                    enabled: !root.probing
                    onClicked: root.checkLogin()
                }
                ActionButton {
                    visible: root.mode === "submit"
                    text: "填入代码"
                    compact: true
                    onClicked: root.autoFillCode()
                }
                ActionButton {
                    visible: root.mode === "submit"
                    text: "复制代码"
                    compact: true
                    onClicked: OJ.copyToClipboard(root.sourceCode)
                }
                ActionButton {
                    visible: OJ.canLogout
                    text: "退出登录"
                    compact: true
                    onClicked: OJ.requestLogout()
                }
                ActionButton {
                    text: "关闭"
                    compact: true
                    onClicked: root.close()
                }
            }
        }

        WebView2Item {
            id: web
            Layout.fillWidth: true
            Layout.fillHeight: true
            profileName: "luogu"
            restrictToLuogu: true
            assetsDirectory: OJ.webAssetsDirectory
            visible: root.opened && !root.autoHidden && !root.nativeSuspended

            onAvailableChanged: {
                if (!available && lastError.length > 0) {
                    root.preparingLogin = false
                    loginFallbackTimer.stop()
                    loginNavigateTimer.stop()
                    root.statusText = "WebView2: " + lastError
                }
            }

            onLoadFinished: function(success, error) {
                openPageTimer.stop()
                if (root.preparingLogin) {
                    if (!success) {
                        root.statusText = "洛谷页面加载失败，正在重试登录页…"
                        loginNavigateTimer.restart()
                        return
                    }
                    if (!root.prepareLogoutIssued) {
                        root.forceLogoutForLogin()
                        return
                    }
                    return
                }
                if (root.logoutActive) {
                    if (!success) {
                        root.finishLogoutFailure("洛谷官方退出页面加载失败：" + error)
                        return
                    }
                    if (root.logoutPostIssued) {
                        logoutVerifyTimer.start()
                        return
                    }
                    if (root.logoutAttempts++ > 1) {
                        root.finishLogoutFailure("洛谷官方退出流程未能完成。")
                        return
                    }
                    root.performOfficialLogout()
                    return
                }
                if (!success) {
                    root.statusText = "官方页面加载失败：" + error
                    if (root.autoActive) {
                        root.autoPhase = "Failed"
                        root.autoMessage = "后台官方页面加载失败：" + error
                        autoConfirmTimer.stop()
                    }
                    return
                }
                root.updateRecordFromUrl()
                if (root.pageVisible)
                    web.focusWebView()
                if (root.autoActive) {
                    if (root.recordId.length > 0) {
                        root.autoPhase = "WaitingForJudge"
                        root.autoMessage = "已获取官方记录 R" + root.recordId + "，正在读取评测…"
                    } else if (String(web.currentUrl).indexOf("/auth/login") >= 0) {
                        root.autoPhase = "NeedLogin"
                        root.autoMessage = "登录会话已失效；不会提交，也不会自动显示官方网页。请通过顶部登录入口重新登录。"
                        OJ.markSessionExpired("自动提交流程发现洛谷登录会话已失效。")
                    } else if (root.mode === "submit") {
                        root.autoPhase = "WaitingForEditor"
                        root.autoMessage = "官方提交页已加载，正在准备编辑器…"
                        root.autoFillCode()
                    }
                    return
                }
                if (root.mode === "login") {
                    root.statusText = OJ.loggedIn ? "已登录：" + OJ.loggedInUser
                                                  : "正在检查官方页面登录状态…"
                    if (!OJ.loggedIn)
                        loginProbeTimer.restart()
                } else if (root.mode === "submit") {
                    if (String(web.currentUrl).indexOf("/record/") >= 0) {
                        root.updateRecordFromUrl()
                        root.statusText = "已进入官方评测记录页；仅显示能从页面确认的字段。"
                    } else {
                        root.autoFillCode()
                    }
                }
            }
            onCurrentUrlChanged: root.updateRecordFromUrl()
            onNewWindowRequested: function(url) {
                // WebView2 suppresses window.open by default.  Luogu can open
                // its verification UI in a popup window; keep the same session
                // and load that URL in our single hidden browser instead of
                // silently dropping the CAPTCHA.
                if (url && url.length > 0 && url.indexOf("luogu.com.cn") >= 0) {
                    root.autoMessage = "官方弹出验证页面，正在切换…"
                    web.navigateTo(url)
                }
            }
            onLastErrorChanged: {
                if (lastError.length > 0)
                    root.statusText = "WebView2：" + lastError
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            visible: root.mode === "submit" && !root.captchaOnly
            color: Theme.background
            border.width: 1
            border.color: Theme.border

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 12
                spacing: 12

                Text {
                    text: root.recordId.length > 0 ? "记录：R" + root.recordId : "记录：—"
                    color: root.recordId.length > 0 ? Theme.accent : Theme.textMuted
                    font.pixelSize: 11
                }
                Text {
                    text: "状态：" + (root.judgeStatus || "—")
                          + "   得分：" + (root.scoreText || "—")
                          + "   时间：" + (root.timeText ? root.timeText + " ms" : "—")
                          + "   内存：" + (root.memoryText || "—")
                          + "   语言：" + (root.languageText || "—")
                          + "   测试点：" + (root.pointsText || "—")
                    color: root.judgeStatus.length > 0 ? Theme.textSecondary : Theme.textMuted
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: root.codeLengthText.length > 0
                          ? "代码 " + root.codeLengthText
                          : "原生字段仅在能从官方页面可靠解析时显示；否则请直接查看官方记录页。"
                    color: Theme.textMuted
                    font.pixelSize: 9
                    elide: Text.ElideRight
                }
            }
        }
    }

    Timer {
        id: loginFallbackTimer
        interval: 10000
        repeat: false
        onTriggered: {
            if (!web.available) {
                root.preparingLogin = false
                root.statusText = "WebView2: " + web.lastError
                return
            }
            if (root.opened && root.preparingLogin)
                loginNavigateTimer.start()
        }
    }

    Timer {
        id: loginNavigateTimer
        interval: 2500
        repeat: false
        onTriggered: {
            if (!root.opened || !root.preparingLogin)
                return
            if (!web.available) {
                root.preparingLogin = false
                root.statusText = "WebView2: " + web.lastError
                return
            }
            loginFallbackTimer.stop()
            preparingLogin = false
            prepareLogoutIssued = false
            web.clearCookies()
            web.refreshGeometry()
            web.ensureVisible()
            web.raiseToTop()
            autoHidden = false
            root.statusText = "正在打开洛谷官方登录页…"
            web.url = root.loginUrl
        }
    }

    Timer {
        id: loginProbeTimer
        interval: 900
        repeat: true
        onTriggered: {
            if (!root.logoutActive && !OJ.loggedIn && root.opened)
                root.checkLogin()
        }
    }

    Timer {
        id: logoutVerifyTimer
        interval: 1000
        repeat: false
        onTriggered: root.verifyLogout()
    }

    Timer {
        id: logoutPageTimer
        interval: 12000
        repeat: false
        onTriggered: root.finishLogoutFailure("等待洛谷官方退出结果超时。")
    }

    Timer {
        id: fillTimer
        interval: 800
        repeat: false
        onTriggered: {
            if (root.opened && root.mode === "submit")
                root.selectLanguage()
        }
    }

    Timer {
        id: languageTimer
        interval: 450
        repeat: false
        onTriggered: {
            if (root.opened && root.mode === "submit")
                root.fillEditor()
        }
    }

    Timer {
        id: fillVerifyTimer
        interval: 600
        repeat: false
        onTriggered: root.verifyFilledCode()
    }

    Timer {
        id: fillTimeoutTimer
        interval: 5000
        repeat: false
        onTriggered: {
            if (!root.autoActive || root.autoSubmitTriggered)
                return
            if (root.autoPhase !== "WaitingForEditor"
                    && root.autoPhase !== "FillingCode"
                    && root.autoPhase !== "VerifyingSubmission")
                return
            if (root.autoFillRetries < 2) {
                root.autoFillRetries++
                root.fillRequestId++
                root.autoFillStarted = false
                fillTimer.stop()
                languageTimer.stop()
                root.autoPhase = "WaitingForEditor"
                root.autoMessage = "提交编辑器响应超时，正在重试填入…"
                root.autoFillCode()
            } else {
                OJ.copyToClipboard(root.sourceCode)
                root.autoPhase = "ManualRequired"
                root.autoMessage = "代码填入 " + root.autoProblemId + " 超时，已停止自动提交；代码已复制，可手动处理。"
            }
        }
    }

    Timer {
        id: extractTimer
        interval: 900
        repeat: false
        onTriggered: {
            if (root.opened && root.recordId.length > 0)
                root.extractRecord()
        }
    }

    Timer {
        id: settlementDetailTimer
        interval: 700
        repeat: false
        onTriggered: {
            if (!root.autoActive || !root.acceptedRecorded
                    || root.recordId.length === 0)
                return
            if (root.timeText.length > 0 && root.memoryText.length > 0
                    && root.codeLengthText.length > 0)
                return
            if (root.settlementDetailPolls >= 6)
                return
            root.extractAttempts = 0
            root.extractRecord()
        }
    }

    Timer {
        id: captchaCssTimer
        interval: 200
        repeat: true
        onTriggered: {
            if (!root.captchaOnly) {
                captchaCssTimer.stop()
                return
            }
            root.applyCaptchaOnlyCss()
            root.captchaCssTicks++
            if (root.captchaCssTicks >= 8)
                captchaCssTimer.stop()
        }
    }

    Timer {
        id: showPageTimer
        interval: 60
        repeat: true
        onTriggered: {
            if (!root.pageVisible || root.autoHidden) {
                showPageTimer.stop()
                return
            }
            web.ensureVisible()
            web.refreshGeometry()
            web.raiseToTop()
            root.showPageTicks++
            if (root.showPageTicks >= 5)
                showPageTimer.stop()
        }
    }

    Timer {
        id: loginCookieDelayTimer
        interval: 350
        repeat: false
        onTriggered: {
            if (root.pendingLoginUid.length > 0 && root.opened)
                root.requestSessionCookies(root.pendingLoginUid)
        }
    }

    Timer {
        id: cookieRetryTimer
        interval: 700
        repeat: false
        onTriggered: {
            if (root.cookieRequestUid.length === 0 || !root.opened)
                return
            web.requestCookies("https://www.luogu.com.cn/")
            cookieRequestTimer.restart()
        }
    }

    Timer {
        id: cookieRequestTimer
        interval: 12000
        repeat: false
        onTriggered: {
            if (root.cookieRequestUid.length === 0)
                return
            const hadPendingLogin = root.pendingLoginUid.length > 0
            root.cookieRequestUid = ""
            root.pendingLoginUid = ""
            root.pendingLoginUser = ""
            root.closeCookieProbeAndRestore()
            if (hadPendingLogin && root.opened)
                root.close()
            root.sessionCookiesFailed("读取洛谷登录会话超时，请重新登录洛谷。")
        }
    }

    Connections {
        target: web
        function onCookiesReady(url, cookieHeader) {
            if (root.cookieRequestUid.length === 0)
                return
            cookieRequestTimer.stop()
            const uid = root.cookieRequestUid
            const pendingLogin = root.pendingLoginUid.length > 0
            root.cookieRequestUid = ""
            root.pendingLoginUid = ""
            root.pendingLoginUser = ""
            const header = String(cookieHeader || "").trim()
            if (header.length === 0) {
                // Login redirects and Set-Cookie can land a fraction after the
                // DOM shows the user.  Retry inside the still-open login window
                // before failing the sync.
                if (root.cookieRequestAttempts < 3) {
                    root.cookieRequestAttempts++
                    cookieRequestTimer.stop()
                    root.statusText = "正在读取新登录会话…"
                    cookieRetryTimer.start()
                    return
                }
                if (pendingLogin && root.opened)
                    root.close()
                root.closeCookieProbeAndRestore()
                root.sessionCookiesFailed("未取得洛谷登录会话，请重新登录洛谷。")
                return
            }
            if (pendingLogin) {
                // Login succeeded and the new Cookie is in hand.  Close the
                // login window first, then let Main continue the same sync.
                if (root.opened)
                    root.close()
                root.sessionCookiesReady(uid, header)
                return
            }
            // Keep the hidden probe open.  First-binding login will reuse this
            // exact popup, and already-bound sync closes it on completion.
            root.cookieProbeHeldOpen = root.cookieProbeOpened
            root.sessionCookiesReady(uid, header)
        }
    }

    Timer {
        id: openPageTimer
        interval: 20000
        repeat: false
        onTriggered: {
            if (!root.autoActive || root.autoSubmitTriggered)
                return
            if (root.autoPhase === "OpeningOfficialPage"
                    || root.autoPhase === "WaitingForEditor") {
                if (root.pageLoadRetries < 2) {
                    root.pageLoadRetries++
                    root.autoMessage = "官方页面加载较慢，继续等待；不会重复提交。"
                    openPageTimer.restart()
                    return
                }
                root.autoPhase = "ManualRequired"
                root.autoMessage = "官方页面长时间未加载完成，未确认本次提交；请检查网络后重试。"
                captchaProbeTimer.stop()
                autoConfirmTimer.stop()
            }
        }
    }

    Timer {
        id: raiseTimer
        interval: 80
        repeat: false
        onTriggered: {
            if (!root.autoHidden && root.opened)
                web.raiseToTop()
        }
    }

    Timer {
        id: autoTriggerTimer
        interval: 800
        repeat: false
        onTriggered: {
            if (root.autoActive && root.mode === "submit")
                root.autoTriggerSubmit()
        }
    }

    Timer {
        id: captchaProbeTimer
        interval: 700
        repeat: true
        onTriggered: {
            if (root.autoActive && String(web.currentUrl).indexOf("/record/") < 0)
                root.probeCaptcha()
        }
    }

    Timer {
        id: captchaRefreshTimer
        interval: 700
        repeat: false
        onTriggered: captchaProbeTimer.start()
    }

    Timer {
        id: captchaResyncTimer
        interval: 550
        repeat: false
        onTriggered: root.probeCaptcha(true)
    }

    Timer {
        id: captchaVerifyTimer
        interval: 900
        repeat: true
        onTriggered: {
            if (!root.captchaActive)
                return
            if (String(web.currentUrl).indexOf("/record/") >= 0) {
                root.finishCaptchaSuccess()
                return
            }
            root.captchaVerifyTicks++
            web.runJavaScript(
                "(function(){" +
                "const vis=function(e){const r=e.getBoundingClientRect();return r.width>1&&r.height>1;};" +
                "const p=Array.from(document.querySelectorAll('.swal2-popup')).find(function(e){return vis(e)&&e.innerText.indexOf('验证码')>=0;});" +
                "return JSON.stringify({present:!!p,error:p?/验证码错误|验证码不正确|请重试|已过期|已失效/.test(p.innerText):false,url:location.href});" +
                "})()",
                function(result) {
                    let info = root.decodedResult(result)
                    if (typeof info === "string") {
                        try { info = JSON.parse(info) } catch (e) { info = {} }
                    }
                    if (!info || root.captchaVerifying === false)
                        return
                    if (info.present && info.error) {
                        root.captchaVerifying = false
                        root.captchaVerifyTimer.stop()
                        root.autoPhase = "CaptchaRejected"
                        root.autoMessage = "验证码错误，请重新输入或刷新验证码。"
                        root.captchaVerifyFailed("验证码错误，请重新输入或刷新验证码。")
                    } else if (!info.present && root.captchaVerifyTicks > 8) {
                        root.captchaVerifying = false
                        root.captchaVerifyTimer.stop()
                        root.captchaActive = false
                        root.autoPhase = "SubmissionUnconfirmed"
                        root.autoMessage = "已提交验证码但尚未确认记录，不会自动重复提交。"
                        root.captchaVerifyFailed("验证结果尚未确认，请查看官方记录；不会自动重复提交。")
                    } else if (root.captchaVerifyTicks > 12) {
                        root.captchaVerifying = false
                        root.captchaVerifyTimer.stop()
                        root.autoPhase = "SubmissionUnconfirmed"
                        root.autoMessage = "验证码结果超时，不会自动重复提交。"
                        root.captchaVerifyFailed("验证码结果超时，请查看官方记录。")
                    }
                })
        }
    }

    Timer {
        id: autoConfirmTimer
        interval: 1000
        repeat: true
        onTriggered: {
            if (!root.autoActive)
                return
            if (root.recordId.length > 0 || String(web.currentUrl).indexOf("/record/") >= 0) {
                autoConfirmTimer.stop()
                return
            }
            root.autoConfirmTicks++
            if (root.autoConfirmTicks < 15)
                return
            autoConfirmTimer.stop()
            web.runJavaScript(
                "(function(){" +
                "const text=document.body?document.body.innerText:'';" +
                "return JSON.stringify({url:location.href,verify:/验证码|安全验证|人机验证|请完成验证|Cloudflare|提交失败|提交过于频繁/i.test(text)});" +
                "})()",
                function(result) {
                    let info = root.decodedResult(result)
                    if (typeof info === "string") {
                        try { info = JSON.parse(info) } catch (e) { info = {} }
                    }
                    if (root.autoPhase === "Finished" || root.recordId.length > 0)
                        return
                    if (info && info.verify) {
                        // Do not show the full official page.  Show only the
                        // central CAPTCHA form in a compact official-page view.
                        root.showCaptchaOnly()
                    } else {
                        root.autoPhase = "SubmissionUnconfirmed"
                        root.autoMessage = "未确认洛谷是否接收本次提交；请查看官方记录，不会自动重试。"
                    }
                })
        }
    }

    Timer {
        id: recordReloadTimer
        interval: 1100
        repeat: false
        onTriggered: {
            if (root.autoActive && root.recordId.length > 0
                    && (root.autoPhase === "WaitingForJudge"
                        || root.autoPhase === "Judging")) {
                root.extractAttempts = 0
                root.extractRecord()
            }
        }
    }

    Timer {
        id: judgePollTimer
        interval: 1800
        repeat: false
        onTriggered: {
            if (!root.autoActive || root.recordId.length === 0)
                return
            // Do not turn a slow judge into an invented UKE/Unknown verdict.
            // Keep the inline button in Judging and keep polling until the
            // official record exposes a terminal status.
            // The Luogu record page can be opened while the judge is still
            // running and its DOM may not update by itself.  Reload it before
            // reading again; otherwise the native card stays "Judging" even
            // after the official page has the final status.
            if (root.autoPhase === "WaitingForJudge" || root.autoPhase === "Judging")
                web.reload()
            recordReloadTimer.start()
        }
    }

    onClosed: {
        logoutVerifyTimer.stop()
        logoutPageTimer.stop()
        loginFallbackTimer.stop()
        loginNavigateTimer.stop()
        loginCookieDelayTimer.stop()
        cookieRetryTimer.stop()
        preparingLogin = false
        prepareLogoutIssued = false
        autoHidden = false
        if (root.pendingLoginUid.length > 0) {
            root.pendingLoginUid = ""
            root.pendingLoginUser = ""
            root.sessionCookiesFailed("登录窗口已关闭，未能读取新会话。")
        }
        if (root.logoutActive) {
            // The hidden browser was closed before the official result arrived.
            root.logoutActive = false
            OJ.cancelLogout()
        }
        loginProbeTimer.stop()
        fillTimer.stop()
        languageTimer.stop()
        fillTimeoutTimer.stop()
        fillVerifyTimer.stop()
        extractTimer.stop()
        settlementDetailTimer.stop()
        autoTriggerTimer.stop()
        autoConfirmTimer.stop()
        judgePollTimer.stop()
        openPageTimer.stop()
        raiseTimer.stop()
        showPageTimer.stop()
        captchaCssTimer.stop()
        captchaVerifyTimer.stop()
        captchaRefreshTimer.stop()
        captchaResyncTimer.stop()
        captchaProbeTimer.stop()
        recordReloadTimer.stop()
        cookieRequestTimer.stop()
        pageVisible = false
        captchaOnly = false
        if (autoActive && !autoSubmitTriggered && autoPhase !== "Finished") {
            autoPhase = "Cancelled"
            autoMessage = "自动提交已取消，未执行正式提交。"
            autoActive = false
        }
        if (!OJ.loggedIn
                && OJ.authStateName !== "loggedOut"
                && OJ.authStateName !== "logoutFailed")
            OJ.markLoginUnconfirmed("登录未完成")
    }

    Connections {
        target: KideAccount
        function onSessionChanged() {
            if (!root.autoActive)
                return
            if (root.submissionKideUser.length > 0
                    && KideAccount.currentUser !== root.submissionKideUser) {
                // A late result from the previous KIDE account must not keep
                // the next account's submit control locked as "judging".
                root.autoActive = false
                root.autoPhase = "Cancelled"
                root.autoSubmitTriggered = false
                root.autoMessage = "KIDE 账号已切换，上一提交上下文已取消。"
                root.autoHidden = true
            }
        }
    }
}
