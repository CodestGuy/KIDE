#include "oj/OJManager.h"

#include "oj/ProblemRenderer.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

namespace {

// The portable build can run at low integrity (for example directly from
// D:\KIDE).  A low-integrity process can read HKCU\Software but cannot reliably
// write it, so QSettings silently becomes read-only there.  Keep the OJ auth
// hint in a small INI file in a directory that the process can actually write.
QString ojAuthSettingsPath()
{
    static const QString path = [] {
        const QStringList candidates{
            QDir(QCoreApplication::applicationDirPath())
                .filePath(QStringLiteral("kide-oj.ini")),
            QDir(QStandardPaths::writableLocation(
                     QStandardPaths::AppLocalDataLocation))
                .filePath(QStringLiteral("kide-oj.ini")),
            QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                .filePath(QStringLiteral("kide-oj.ini")),
        };
        for (const QString &candidate : candidates) {
            if (candidate.isEmpty())
                continue;
            const QFileInfo info(candidate);
            QDir().mkpath(info.absolutePath());
            QSettings probe(candidate, QSettings::IniFormat);
            probe.setValue(QStringLiteral("__write_probe"), 1);
            probe.sync();
            const bool writable = probe.status() == QSettings::NoError;
            probe.remove(QStringLiteral("__write_probe"));
            probe.sync();
            if (writable)
                return candidate;
        }
        return QString();
    }();
    return path;
}

void clearPersistedLuoguSession()
{
    QSettings settings(ojAuthSettingsPath(), QSettings::IniFormat);
    settings.remove(QStringLiteral("oj/luoguUser"));
    settings.remove(QStringLiteral("oj/luoguUid"));
    settings.remove(QStringLiteral("oj/luoguSessionReady"));
    settings.sync();
}

} // namespace

OJManager::OJManager(QObject *parent)
    : QObject(parent)
{
    connect(&m_provider, &OJProvider::authStateChanged, this, [this] {
        emit authChanged();
        emit statusChanged();
    });
    connect(&m_problemProvider, &LuoguProblemProvider::loadingChanged, this,
            &OJManager::setLoading);
    connect(&m_problemProvider, &LuoguProblemProvider::problemLoaded, this,
            &OJManager::handleProblemLoaded);
    connect(&m_problemProvider, &LuoguProblemProvider::loadFailed, this,
            &OJManager::handleLoadFailed);
    m_status = QStringLiteral("尚未选择题目");

    // The official session lives in the persistent WebView2 profile.  Remember
    // the last confirmed account as a UX hint so a warm start does not show the
    // "登录 / 仅浏览" chooser again.  A later official-page probe still decides
    // whether the cookie session is actually usable; if it expired, the submit
    // page exposes the login form instead of silently claiming success.
    QSettings settings(ojAuthSettingsPath(), QSettings::IniFormat);
    QString rememberedUser =
        settings.value(QStringLiteral("oj/luoguUser")).toString().trimmed();
    QString rememberedUid =
        settings.value(QStringLiteral("oj/luoguUid")).toString().trimmed();
    const bool sessionReady =
        settings.value(QStringLiteral("oj/luoguSessionReady"), false).toBool();
    if (rememberedUser.isEmpty()) {
        // Preserve the login hint written by the historical ContestIDE
        // application identity.  The WebView2 profile itself also stays on its
        // legacy path, so an existing Luogu session remains usable.
        QSettings legacy(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"));
        rememberedUser =
            legacy.value(QStringLiteral("oj/luoguUser")).toString().trimmed();
        if (!rememberedUser.isEmpty())
            settings.setValue(QStringLiteral("oj/luoguUser"), rememberedUser);
    }
    if (!rememberedUser.isEmpty() && !sessionReady) {
        // A remembered name alone is not a session.  Older builds (and the
        // ContestIDE profile migration) could leave oj/luoguUser behind after
        // the WebView2 cookie store had already been replaced.  Showing that
        // as LoggedIn creates a fake account state whose logout can never be
        // confirmed by the official page.  Require the profile-backed session
        // marker written by a confirmed login.
        rememberedUser.clear();
        rememberedUid.clear();
        settings.remove(QStringLiteral("oj/luoguUser"));
        settings.remove(QStringLiteral("oj/luoguUid"));
        settings.setValue(QStringLiteral("oj/luoguAuthState"),
                          QStringLiteral("loggedOut"));
        QSettings legacy(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"));
        legacy.remove(QStringLiteral("oj/luoguUser"));
        legacy.remove(QStringLiteral("oj/luoguUid"));
        legacy.sync();
        settings.sync();
    }
    if (!rememberedUser.isEmpty()) {
        m_loggedInUser = rememberedUser;
        bool uidValid = !rememberedUid.isEmpty() && rememberedUid.size() <= 20;
        for (const QChar ch : rememberedUid) {
            if (!ch.isDigit())
                uidValid = false;
        }
        if (uidValid)
            m_loggedInUid = rememberedUid;
        m_provider.applyAuthState(OJProvider::AuthState::LoggedIn);
        m_status = QStringLiteral("已恢复洛谷登录：%1").arg(rememberedUser);
    } else {
        // Preserve the clearly-known signed-out state across restarts instead
        // of showing "状态未知" after a successful official logout.  Unknown is
        // still used on a first run, where the access chooser is appropriate.
        const QString hint =
            settings.value(QStringLiteral("oj/luoguAuthState")).toString();
        if (hint == QStringLiteral("loggedOut")
            || hint == QStringLiteral("guest")) {
            m_provider.applyAuthState(OJProvider::AuthState::LoggedOut);
            m_status = QStringLiteral("当前未登录洛谷。");
        } else if (hint == QStringLiteral("sessionExpired")) {
            m_provider.applyAuthState(OJProvider::AuthState::SessionExpired);
            m_status = QStringLiteral("洛谷登录会话已过期，请重新登录。");
        }
    }
    m_authStore.setState(platformId(), m_provider.authState(), m_loggedInUser);
    m_authStore.setExternalUid(platformId(), m_loggedInUid);
}

OJProvider::AuthState OJManager::currentAuthState() const
{
    return m_authStore.stateFor(platformId());
}

QString OJManager::authStateText() const
{
    switch (currentAuthState()) {
    case OJProvider::AuthState::Guest:
    case OJProvider::AuthState::LoggedOut:
        return QStringLiteral("未登录");
    case OJProvider::AuthState::LoggedIn:
        return QStringLiteral("已登录");
    case OJProvider::AuthState::Checking:
        return QStringLiteral("检查中…");
    case OJProvider::AuthState::LoggingIn:
        return QStringLiteral("登录中…");
    case OJProvider::AuthState::LoggingOut:
        return QStringLiteral("退出中…");
    case OJProvider::AuthState::SessionExpired:
        return QStringLiteral("登录已过期");
    case OJProvider::AuthState::LoginFailed:
        return QStringLiteral("登录失败");
    case OJProvider::AuthState::LogoutFailed:
        return QStringLiteral("退出失败");
    case OJProvider::AuthState::Unknown:
    default:
        return QStringLiteral("状态未知");
    }
}

QString OJManager::authStateName() const
{
    switch (currentAuthState()) {
    case OJProvider::AuthState::Guest:
        return QStringLiteral("guest");
    case OJProvider::AuthState::LoggedOut:
        return QStringLiteral("loggedOut");
    case OJProvider::AuthState::Checking:
        return QStringLiteral("checking");
    case OJProvider::AuthState::LoggingIn:
        return QStringLiteral("loggingIn");
    case OJProvider::AuthState::LoggedIn:
        return QStringLiteral("loggedIn");
    case OJProvider::AuthState::LoggingOut:
        return QStringLiteral("loggingOut");
    case OJProvider::AuthState::SessionExpired:
        return QStringLiteral("sessionExpired");
    case OJProvider::AuthState::LoginFailed:
        return QStringLiteral("loginFailed");
    case OJProvider::AuthState::LogoutFailed:
        return QStringLiteral("logoutFailed");
    case OJProvider::AuthState::Unknown:
    default:
        return QStringLiteral("unknown");
    }
}

bool OJManager::isGuest() const
{
    const auto state = currentAuthState();
    return state == OJProvider::AuthState::Guest
        || state == OJProvider::AuthState::LoggedOut;
}

bool OJManager::isLoggedIn() const
{
    return currentAuthState() == OJProvider::AuthState::LoggedIn;
}

bool OJManager::isAuthBusy() const
{
    const auto state = currentAuthState();
    return state == OJProvider::AuthState::Checking
        || state == OJProvider::AuthState::LoggingIn
        || state == OJProvider::AuthState::LoggingOut;
}

bool OJManager::canLogin() const
{
    const auto state = currentAuthState();
    return !isAuthBusy() && state != OJProvider::AuthState::LoggedIn
        && state != OJProvider::AuthState::LogoutFailed;
}

bool OJManager::canLogout() const
{
    const auto state = currentAuthState();
    return !isAuthBusy()
        && (state == OJProvider::AuthState::LoggedIn
            || state == OJProvider::AuthState::LogoutFailed);
}

bool OJManager::needsAccessChoice() const
{
    return currentAuthState() == OJProvider::AuthState::Unknown;
}

QString OJManager::webAssetsDirectory() const
{
    return ProblemRenderer::assetsDirectory();
}

QVariantList OJManager::samples() const
{
    QVariantList list;
    for (const SampleData &sample : m_problem.samples) {
        QVariantMap map;
        map.insert(QStringLiteral("input"), sample.input);
        map.insert(QStringLiteral("expectedOutput"), sample.expectedOutput);
        list.append(map);
    }
    return list;
}

void OJManager::selectPlatform(const QString &platformId)
{
    if (platformId != QStringLiteral("luogu")) {
        setStatus(QStringLiteral("当前版本只支持洛谷。"));
        return;
    }

    // Luogu is currently the only registered provider.  Keeping the current
    // state in the per-platform store still makes the selected-platform lookup
    // explicit and leaves the future provider registry isolated by ID.
    const auto state = m_authStore.stateFor(platformId);
    m_loggedInUser = m_authStore.userFor(platformId);
    m_loggedInUid = m_authStore.externalUidFor(platformId);
    m_provider.applyAuthState(state);
    emit platformChanged();
    if (needsAccessChoice())
        ensureAccessChoice();
}

bool OJManager::ensureAccessChoice()
{
    if (needsAccessChoice()) {
        emit accessDialogRequested();
        return false;
    }
    return true;
}

void OJManager::setGuestMode()
{
    m_authStore.setState(platformId(), OJProvider::AuthState::Guest);
    m_authStore.clearUser(platformId());
    m_loggedInUser.clear();
    m_loggedInUid.clear();
    clearPersistedLuoguSession();
    QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
        .remove(QStringLiteral("oj/luoguUser"));
    QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
        .remove(QStringLiteral("oj/luoguUid"));
    m_provider.setGuestMode();
    setAuthStateHint(QStringLiteral("guest"));
    m_status = QStringLiteral("仅浏览模式：可阅读题面、运行本地样例，不能提交。");
    emit statusChanged();
}

void OJManager::setAuthStateHint(const QString &state)
{
    if (platformId() == QStringLiteral("luogu")) {
        QSettings settings(ojAuthSettingsPath(), QSettings::IniFormat);
        settings.setValue(QStringLiteral("oj/luoguAuthState"), state);
        settings.sync();
    }
}

void OJManager::setStateForPlatform(const QString &platformId,
                                    OJProvider::AuthState state,
                                    const QString &user)
{
    if (platformId.isEmpty())
        return;
    m_authStore.setState(platformId, state, user);
    if (state != OJProvider::AuthState::LoggedIn
        && state != OJProvider::AuthState::LogoutFailed) {
        m_authStore.setExternalUid(platformId, {});
    }
    if (platformId == this->platformId()) {
        m_loggedInUser = m_authStore.userFor(platformId);
        m_loggedInUid = m_authStore.externalUidFor(platformId);
        // OJProvider is retained as the per-provider compatibility surface;
        // OJAuthStore remains the source of truth for platform isolation.
        m_provider.applyAuthState(state);
    } else {
        emit authChanged();
        emit statusChanged();
    }
}

void OJManager::requestRemoteSubmit()
{
    if (!isLoggedIn()) {
        beginLogin();
        return;
    }
    // The actual page and submission controls live in LuoguSubmissionDialog.
    emit notificationRequested(QStringLiteral("请在官方提交窗口中确认代码并提交。"), false);
}

void OJManager::beginLogin()
{
    const auto state = currentAuthState();
    if (state == OJProvider::AuthState::LoggedIn
        || state == OJProvider::AuthState::LoggingOut)
        return;

    if (state != OJProvider::AuthState::LoggingIn) {
        m_loginPlatformId = platformId();
        m_loginRequestToken = m_authStore.beginRequest(m_loginPlatformId);
        setStateForPlatform(m_loginPlatformId, OJProvider::AuthState::LoggingIn);
    }
    // Re-emit even while LoggingIn: if the first native dialog failed to become
    // visible, the status button must be able to reopen the same login window
    // instead of leaving the user stuck with no response.
    m_status = QStringLiteral("正在打开洛谷官方登录页…");
    emit statusChanged();
    emit loginDialogRequested();
}

void OJManager::requestLogin()
{
    beginLogin();
}

void OJManager::confirmLogin(const QString &user)
{
    confirmLoginForPlatformWithUid(
        m_loginPlatformId.isEmpty() ? platformId() : m_loginPlatformId,
        user, {});
}

void OJManager::confirmLoginWithUid(const QString &user, const QString &uid)
{
    confirmLoginForPlatformWithUid(
        m_loginPlatformId.isEmpty() ? platformId() : m_loginPlatformId,
        user, uid);
}

void OJManager::confirmLoginForPlatform(const QString &platformId,
                                        const QString &user)
{
    confirmLoginForPlatformWithUid(platformId, user, {});
}

void OJManager::confirmLoginForPlatformWithUid(const QString &platformId,
                                               const QString &user,
                                               const QString &uid)
{
    const QString trimmed = user.trimmed();
    if (trimmed.isEmpty()) {
        markLoginUnconfirmedForPlatform(
            platformId, QStringLiteral("官方页面没有提供可确认的登录用户。"));
        return;
    }
    if (platformId == m_loginPlatformId
        && m_loginRequestToken != 0
        && !m_authStore.isRequestCurrent(platformId, m_loginRequestToken)) {
        return;
    }

    QString normalizedUid = uid.trimmed();
    if (normalizedUid.size() > 20)
        normalizedUid.clear();
    for (const QChar ch : normalizedUid) {
        if (!ch.isDigit()) {
            normalizedUid.clear();
            break;
        }
    }
    if (platformId == QStringLiteral("luogu")) {
        m_authStore.setExternalUid(platformId, normalizedUid);
        // Keep the account hint and the actual session marker in one QSettings
        // transaction.  Two separate temporary QSettings objects can overwrite
        // each other's cached registry state, which made a successful login
        // look logged-out after a restart.
        QSettings settings(ojAuthSettingsPath(), QSettings::IniFormat);
        settings.setValue(QStringLiteral("oj/luoguUser"), trimmed);
        if (normalizedUid.isEmpty())
            settings.remove(QStringLiteral("oj/luoguUid"));
        else
            settings.setValue(QStringLiteral("oj/luoguUid"), normalizedUid);
        settings.setValue(QStringLiteral("oj/luoguAuthState"),
                          QStringLiteral("loggedIn"));
        settings.setValue(QStringLiteral("oj/luoguSessionReady"), true);
        settings.sync();

        QSettings legacy(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"));
        legacy.setValue(QStringLiteral("oj/luoguUser"), trimmed);
        if (normalizedUid.isEmpty())
            legacy.remove(QStringLiteral("oj/luoguUid"));
        else
            legacy.setValue(QStringLiteral("oj/luoguUid"), normalizedUid);
        legacy.sync();
    } else {
        m_authStore.setExternalUid(platformId, normalizedUid);
    }
    setStateForPlatform(platformId, OJProvider::AuthState::LoggedIn, trimmed);
    if (platformId == this->platformId()) {
        m_loggedInUser = trimmed;
        m_loggedInUid = m_authStore.externalUidFor(platformId);
        m_status = QStringLiteral("已登录%1：%2").arg(platformName(), trimmed);
        emit statusChanged();
        emit notificationRequested(
            QStringLiteral("已确认%1登录状态：%2").arg(platformName(), trimmed), false);
    }
    m_authStore.invalidateRequests(platformId);
    m_loginPlatformId.clear();
    m_loginRequestToken = 0;
}

void OJManager::markLoginUnconfirmed(const QString &reason)
{
    markLoginUnconfirmedForPlatform(
        m_loginPlatformId.isEmpty() ? platformId() : m_loginPlatformId, reason);
}

void OJManager::markLoginUnconfirmedForPlatform(const QString &platformId,
                                                const QString &reason)
{
    if (platformId.isEmpty())
        return;
    m_authStore.clearUser(platformId);
    setStateForPlatform(platformId, OJProvider::AuthState::Guest);
    if (platformId == QStringLiteral("luogu")) {
        // A cancelled login must not leave a remembered user that would make
        // the next launch look logged in without a usable session.
        clearPersistedLuoguSession();
        setAuthStateHint(QStringLiteral("loggedOut"));
        QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
            .remove(QStringLiteral("oj/luoguUser"));
        QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
            .remove(QStringLiteral("oj/luoguUid"));
    }
    if (platformId == this->platformId()) {
        m_loggedInUser.clear();
        m_loggedInUid.clear();
        m_status = reason.isEmpty()
            ? QStringLiteral("登录状态未确认；当前为未登录。")
            : QStringLiteral("登录状态未确认：%1").arg(reason);
        emit statusChanged();
    }
    m_authStore.invalidateRequests(platformId);
    m_loginPlatformId.clear();
    m_loginRequestToken = 0;
}

void OJManager::markSessionExpired(const QString &reason)
{
    m_authStore.clearUser(platformId());
    setStateForPlatform(platformId(), OJProvider::AuthState::SessionExpired);
    if (platformId() == QStringLiteral("luogu")) {
        clearPersistedLuoguSession();
        setAuthStateHint(QStringLiteral("sessionExpired"));
        QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
            .remove(QStringLiteral("oj/luoguUser"));
        QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
            .remove(QStringLiteral("oj/luoguUid"));
    }
    m_loggedInUser.clear();
    m_loggedInUid.clear();
    m_status = reason.isEmpty()
        ? QStringLiteral("洛谷登录会话已过期，请重新登录。")
        : reason;
    emit statusChanged();
    emit notificationRequested(m_status, true);
}

void OJManager::requestLogout()
{
    beginLogout();
}

void OJManager::beginLogout()
{
    if (isAuthBusy())
        return;
    const auto state = currentAuthState();
    if (state != OJProvider::AuthState::LoggedIn
        && state != OJProvider::AuthState::LogoutFailed) {
        return;
    }
    m_logoutPlatformId = platformId();
    m_logoutRequestToken = m_authStore.beginRequest(m_logoutPlatformId);
    setStateForPlatform(m_logoutPlatformId, OJProvider::AuthState::LoggingOut);
    m_status = QStringLiteral("正在退出%1登录…").arg(platformName());
    emit statusChanged();
    // Main.qml asks the real WebView2 auth flow to perform the logout.  The
    // store remains LoggingOut until the official page has confirmed it.
    emit logoutDialogRequested();
}

void OJManager::confirmLogout()
{
    confirmLogoutForPlatform(m_logoutPlatformId.isEmpty() ? platformId()
                                                          : m_logoutPlatformId);
}

void OJManager::confirmLogoutForPlatform(const QString &platformId)
{
    if (platformId.isEmpty())
        return;
    if (platformId == m_logoutPlatformId && m_logoutRequestToken != 0
        && !m_authStore.isRequestCurrent(platformId, m_logoutRequestToken)) {
        return;
    }

    m_authStore.clearUser(platformId);
    setStateForPlatform(platformId, OJProvider::AuthState::LoggedOut);
    if (platformId == QStringLiteral("luogu")) {
        clearPersistedLuoguSession();
        setAuthStateHint(QStringLiteral("loggedOut"));
        QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
            .remove(QStringLiteral("oj/luoguUser"));
        QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
            .remove(QStringLiteral("oj/luoguUid"));
    }
    if (platformId == this->platformId()) {
        m_loggedInUser.clear();
        m_loggedInUid.clear();
        m_status = QStringLiteral("已退出%1登录，当前为未登录。").arg(platformName());
        emit statusChanged();
        emit notificationRequested(m_status, false);
    }
    m_authStore.invalidateRequests(platformId);
    m_logoutPlatformId.clear();
    m_logoutRequestToken = 0;
}

void OJManager::failLogout(const QString &reason)
{
    failLogoutForPlatform(m_logoutPlatformId.isEmpty() ? platformId()
                                                       : m_logoutPlatformId,
                          reason);
}

void OJManager::failLogoutForPlatform(const QString &platformId,
                                      const QString &reason)
{
    if (platformId.isEmpty())
        return;
    setStateForPlatform(platformId, OJProvider::AuthState::LogoutFailed);
    if (platformId == this->platformId()) {
        m_status = reason.isEmpty()
            ? QStringLiteral("退出登录失败；会话可能仍然有效，请重试。")
            : QStringLiteral("退出登录失败：%1").arg(reason);
        emit statusChanged();
        emit notificationRequested(m_status, true);
    }
    m_authStore.invalidateRequests(platformId);
    m_logoutPlatformId.clear();
    m_logoutRequestToken = 0;
}

void OJManager::cancelLogout()
{
    if (m_logoutPlatformId.isEmpty())
        return;
    setStateForPlatform(m_logoutPlatformId, OJProvider::AuthState::LoggedIn);
    setAuthStateHint(QStringLiteral("loggedIn"));
    m_status = QStringLiteral("已取消退出登录。");
    emit statusChanged();
    m_authStore.invalidateRequests(m_logoutPlatformId);
    m_logoutPlatformId.clear();
    m_logoutRequestToken = 0;
}

void OJManager::logout()
{
    // Compatibility entry point; the actual official logout is requested via
    // logoutDialogRequested and confirmed by LuoguBrowserDialog.
    requestLogout();
}

void OJManager::copyToClipboard(const QString &text)
{
    if (QClipboard *clipboard = QGuiApplication::clipboard())
        clipboard->setText(text);
    emit notificationRequested(QStringLiteral("代码已复制到剪贴板，可在官方提交页粘贴。"), false);
}

void OJManager::requestSubmissionDialog(const QString &problemId)
{
    if (problemId.trimmed().isEmpty())
        return;
    emit submissionDialogRequested(problemId.trimmed());
}

void OJManager::requestAutoPreview(const QString &problemId)
{
    if (problemId.trimmed().isEmpty())
        return;
    emit autoPreviewRequested(problemId.trimmed());
}

void OJManager::requestAutoSubmit()
{
    emit autoSubmitRequested();
}

void OJManager::requestRecordInspect(const QString &recordId)
{
    const QString id = recordId.trimmed();
    if (id.isEmpty())
        return;
    for (const QChar c : id) {
        if (!c.isDigit())
            return;
    }
    emit recordInspectRequested(id);
}

void OJManager::requestCaptchaDemo(const QString &dataUrl)
{
    if (dataUrl.startsWith(QStringLiteral("data:image/")))
        emit captchaDemoRequested(dataUrl);
}

void OJManager::requestResultPreview(const QString &recordId)
{
    const QString id = recordId.trimmed();
    if (id.isEmpty())
        return;
    for (const QChar c : id) {
        if (!c.isDigit())
            return;
    }
    emit resultPreviewRequested(id);
}

bool OJManager::loadProblem(const QString &input)
{
    if (!ensureAccessChoice())
        return false;

    QString error;
    const QString problemId = m_provider.normalizeProblemId(input, &error);
    if (problemId.isEmpty()) {
        setError(error);
        return false;
    }
    if (m_loading)
        return false;

    setError({});
    setLoading(true);
    setStatus(QStringLiteral("正在获取洛谷 %1 …").arg(problemId));
    m_problemProvider.fetch(problemId);
    return true;
}

bool OJManager::openProblem(const QString &oj, const QString &problemId)
{
    if (oj.trimmed().compare(m_provider.id(), Qt::CaseInsensitive) != 0)
        return false;
    return loadProblem(problemId);
}

void OJManager::clearProblem()
{
    m_problem = {};
    m_problemHtml.clear();
    setError({});
    setStatus(QStringLiteral("尚未选择题目"));
    emit problemChanged();
}

void OJManager::setLoading(bool loading)
{
    if (m_loading == loading)
        return;
    m_loading = loading;
    emit loadingChanged();
}

void OJManager::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
    if (!error.isEmpty()) {
        m_status = error;
        emit statusChanged();
        emit notificationRequested(error, true);
    }
}

void OJManager::setStatus(const QString &status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void OJManager::handleProblemLoaded(const ProblemData &problem)
{
    m_problem = problem;
    QString renderError;
    m_problemHtml = ProblemRenderer::render(
        problem, QDir(ProblemRenderer::assetsDirectory()).filePath(QStringLiteral("problem.html")),
        &renderError);
    if (!renderError.isEmpty()) {
        setError(renderError);
    } else {
        setError({});
    }
    setLoading(false);
    setStatus(QStringLiteral("已加载 %1 · %2").arg(problem.problemId, problem.title));
    emit problemChanged();
    emit problemLoadFinished(true);
}

void OJManager::handleLoadFailed(const QString &message)
{
    setLoading(false);
    setError(message);
    emit problemLoadFinished(false);
}
