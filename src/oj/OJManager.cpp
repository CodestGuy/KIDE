#include "oj/OJManager.h"

#include "oj/ProblemRenderer.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QGuiApplication>
#include <QSettings>
#include <QUrl>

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
    QSettings settings;
    QString rememberedUser =
        settings.value(QStringLiteral("oj/luoguUser")).toString().trimmed();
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
    if (!rememberedUser.isEmpty()) {
        m_loggedInUser = rememberedUser;
        m_provider.applyAuthState(OJProvider::AuthState::LoggedIn);
        m_status = QStringLiteral("已恢复洛谷登录：%1").arg(rememberedUser);
    }
}

QString OJManager::authStateText() const
{
    switch (m_provider.authState()) {
    case OJProvider::AuthState::Guest:
        return QStringLiteral("仅浏览");
    case OJProvider::AuthState::LoggedIn:
        return QStringLiteral("已登录");
    case OJProvider::AuthState::Checking:
        return QStringLiteral("检查中");
    case OJProvider::AuthState::LoggingIn:
        return QStringLiteral("登录中");
    case OJProvider::AuthState::SessionExpired:
        return QStringLiteral("会话过期");
    case OJProvider::AuthState::LoginFailed:
        return QStringLiteral("登录失败");
    case OJProvider::AuthState::Unknown:
    default:
        return QStringLiteral("未确认");
    }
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
    emit platformChanged();
    if (needsAccessChoice())
        ensureAccessChoice();
}

bool OJManager::ensureAccessChoice()
{
    if (m_provider.authState() == OJProvider::AuthState::Unknown) {
        emit accessDialogRequested();
        return false;
    }
    return true;
}

void OJManager::setGuestMode()
{
    m_provider.setGuestMode();
    m_status = QStringLiteral("仅浏览模式：可阅读题面、运行本地样例，不能提交。");
    emit statusChanged();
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
    if (isLoggedIn())
        return;
    m_provider.applyAuthState(OJProvider::AuthState::LoggingIn);
    m_status = QStringLiteral("请在 IDE 内的洛谷官方登录页完成登录。");
    emit statusChanged();
    emit loginDialogRequested();
}

void OJManager::requestLogin()
{
    beginLogin();
}

void OJManager::confirmLogin(const QString &user)
{
    const QString trimmed = user.trimmed();
    if (trimmed.isEmpty()) {
        markLoginUnconfirmed(QStringLiteral("官方页面没有提供可确认的登录用户。"));
        return;
    }
    m_loggedInUser = trimmed;
    QSettings settings;
    settings.setValue(QStringLiteral("oj/luoguUser"), trimmed);
    QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
        .setValue(QStringLiteral("oj/luoguUser"), trimmed);
    m_provider.applyAuthState(OJProvider::AuthState::LoggedIn);
    m_status = QStringLiteral("已登录洛谷：%1").arg(trimmed);
    emit authChanged();
    emit statusChanged();
    emit notificationRequested(QStringLiteral("已确认洛谷登录状态：%1").arg(trimmed), false);
}

void OJManager::markLoginUnconfirmed(const QString &reason)
{
    m_loggedInUser.clear();
    QSettings().remove(QStringLiteral("oj/luoguUser"));
    QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
        .remove(QStringLiteral("oj/luoguUser"));
    m_provider.applyAuthState(OJProvider::AuthState::Guest);
    m_status = reason.isEmpty()
        ? QStringLiteral("登录状态未确认；当前仅浏览。")
        : QStringLiteral("登录状态未确认：%1").arg(reason);
    emit authChanged();
    emit statusChanged();
}

void OJManager::logout()
{
    m_loggedInUser.clear();
    QSettings().remove(QStringLiteral("oj/luoguUser"));
    QSettings(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"))
        .remove(QStringLiteral("oj/luoguUser"));
    m_provider.applyAuthState(OJProvider::AuthState::Guest);
    m_status = QStringLiteral("已退出洛谷登录，当前为仅浏览。");
    emit authChanged();
    emit statusChanged();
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
}

void OJManager::handleLoadFailed(const QString &message)
{
    setLoading(false);
    setError(message);
}
