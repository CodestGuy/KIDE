#include "account/KideAccountController.h"

#include "account/KideRemoteApiConfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSaveFile>
#include <QSettings>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QStandardPaths>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincred.h>
#endif

namespace {
constexpr auto kSessionTarget = "KIDE/session/token";
constexpr auto kLegacyPasswordTarget = "KIDE/local-account/password";
constexpr int kTransferTimeoutMs = 12000;
constexpr int kTokenVersion = 1;

QString normalizedEmail(const QString &raw)
{
    return raw.trimmed().toLower();
}

bool isAsciiAlnum(QChar ch)
{
    const ushort c = ch.unicode();
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
        || (c >= '0' && c <= '9');
}

bool validEmailAddress(const QString &raw)
{
    const QString email = raw.trimmed();
    if (email.isEmpty() || email.toUtf8().size() > 254)
        return false;
    if (email.contains(QLatin1Char(' ')) || email.contains(QLatin1Char('\t'))
        || email.contains(QLatin1Char('\r')) || email.contains(QLatin1Char('\n')))
        return false;
    if (email.count(QLatin1Char('@')) != 1)
        return false;
    const int at = email.indexOf(QLatin1Char('@'));
    const QString local = email.left(at);
    const QString domain = email.mid(at + 1);
    if (local.isEmpty() || local.toUtf8().size() > 64
        || domain.isEmpty() || domain.toUtf8().size() > 253)
        return false;
    if (local.startsWith(QLatin1Char('.')) || local.endsWith(QLatin1Char('.'))
        || local.contains(QStringLiteral("..")))
        return false;
    const QString allowedLocal = QStringLiteral("!#$%&'*+/=?^_`{|}~.-");
    for (const QChar ch : local) {
        if (!isAsciiAlnum(ch) && !allowedLocal.contains(ch))
            return false;
    }
    if (domain.startsWith(QLatin1Char('.')) || domain.endsWith(QLatin1Char('.'))
        || domain.contains(QStringLiteral("..")) || !domain.contains(QLatin1Char('.')))
        return false;
    const QStringList labels = domain.split(QLatin1Char('.'));
    for (const QString &label : labels) {
        if (label.isEmpty() || label.size() > 63
            || label.startsWith(QLatin1Char('-')) || label.endsWith(QLatin1Char('-')))
            return false;
        for (const QChar ch : label) {
            if (!isAsciiAlnum(ch) && ch != QLatin1Char('-'))
                return false;
        }
    }
    const QString tld = labels.constLast();
    if (tld.size() < 2)
        return false;
    for (const QChar ch : tld) {
        if (!ch.isLetter())
            return false;
    }
    return true;
}
}

KideAccountController::KideAccountController(KideRemoteApiConfig *config, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_network(new QNetworkAccessManager(this))
{
}

KideAccountController::~KideAccountController()
{
    if (m_reply)
        m_reply->abort();
}

void KideAccountController::load()
{
    if (m_loaded)
        return;

    QSettings settings;
    m_username = settings.value(QStringLiteral("kideAccount/username")).toString();
    settings.remove(QStringLiteral("kideAccount/password"));
    settings.sync();

#ifdef Q_OS_WIN
    // The old local-demo password credential is never reused for remote auth.
    CredDeleteW(reinterpret_cast<LPCWSTR>(QString::fromLatin1(kLegacyPasswordTarget).utf16()),
                CRED_TYPE_GENERIC, 0);
#endif

    loadSavedToken();
    m_loaded = true;
    m_credentialsLoaded = true;
    emit credentialsLoadedChanged();
    emit usernameChanged();
}

void KideAccountController::login(const QString &username, const QString &password)
{
    if (m_busy)
        return;
    if (!validateUsername(username)) {
        setLastError(QStringLiteral("用户名必须是 3–32 位 ASCII 字符，首字符为字母或数字。"));
        emit loginFailed(m_lastError);
        return;
    }
    if (password.isEmpty() || password.toUtf8().size() > 128) {
        setLastError(QStringLiteral("请输入有效密码。"));
        emit loginFailed(m_lastError);
        return;
    }
    QString error;
    if (!beginRequest(Operation::Login, &error)) {
        setLastError(error);
        emit loginFailed(error);
        return;
    }

    QJsonObject body;
    body.insert(QStringLiteral("username"), username);
    body.insert(QStringLiteral("password"), password);
    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkRequest request = makeRequest(QStringLiteral("/v1/auth/login"), true, &error);
    if (error.isEmpty() && !configureSsl(request, &error)) {
        setBusy(false);
        setLastError(error);
        emit loginFailed(error);
        return;
    }
    if (!error.isEmpty()) {
        setBusy(false);
        setLastError(error);
        emit loginFailed(error);
        return;
    }

    const quint64 requestId = m_requestId;
    m_operation = Operation::Login;
    m_reply = m_network->post(request, payload);
    connect(m_reply, &QNetworkReply::finished, this, [this, requestId] {
        if (requestId != m_requestId || !m_reply)
            return;
        handleReply(m_reply, Operation::Login, requestId);
    });
}

void KideAccountController::registerAccount(const QString &username, const QString &email,
                                            const QString &password)
{
    if (m_busy)
        return;
    if (!validateUsername(username)) {
        setLastError(QStringLiteral("用户名必须是 3–32 位 ASCII 字符，首字符为字母或数字。"));
        emit registrationFailed(m_lastError);
        return;
    }
    if (!validateEmail(email)) {
        setLastError(QStringLiteral("请输入有效的电子邮箱地址。"));
        emit registrationFailed(m_lastError);
        return;
    }
    if (!validatePassword(password)) {
        setLastError(QStringLiteral("密码长度必须为 8–128 个 UTF-8 字节。"));
        emit registrationFailed(m_lastError);
        return;
    }

    QString error;
    if (!beginRequest(Operation::Register, &error)) {
        setLastError(error);
        emit registrationFailed(error);
        return;
    }
    QJsonObject body;
    body.insert(QStringLiteral("username"), username);
    body.insert(QStringLiteral("email"), email.trimmed());
    body.insert(QStringLiteral("password"), password);
    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);

    QNetworkRequest request = makeRequest(QStringLiteral("/v1/auth/register"), true, &error);
    if (error.isEmpty() && !configureSsl(request, &error)) {
        setBusy(false);
        setLastError(error);
        emit registrationFailed(error);
        return;
    }
    if (!error.isEmpty()) {
        setBusy(false);
        setLastError(error);
        emit registrationFailed(error);
        return;
    }

    const quint64 requestId = m_requestId;
    m_operation = Operation::Register;
    m_reply = m_network->post(request, payload);
    connect(m_reply, &QNetworkReply::finished, this, [this, requestId] {
        if (requestId != m_requestId || !m_reply)
            return;
        handleReply(m_reply, Operation::Register, requestId);
    });
}

void KideAccountController::continueSession()
{
    if (m_busy)
        return;
    if (m_token.isEmpty() || m_tokenBaseUrl != m_config->baseUrl()
        || !m_sessionAvailable) {
        setLastError(QStringLiteral("没有可恢复的会话，请重新登录。"));
        emit loginFailed(m_lastError);
        return;
    }
    QString error;
    if (!beginRequest(Operation::ContinueSession, &error)) {
        setLastError(error);
        emit loginFailed(error);
        return;
    }
    QNetworkRequest request = makeRequest(QStringLiteral("/v1/auth/me"), false, &error);
    if (error.isEmpty() && !configureSsl(request, &error)) {
        setBusy(false);
        setLastError(error);
        emit loginFailed(error);
        return;
    }
    if (!error.isEmpty()) {
        setBusy(false);
        setLastError(error);
        emit loginFailed(error);
        return;
    }
    request.setRawHeader("Authorization", QByteArray("Bearer ") + m_token);
    const quint64 requestId = m_requestId;
    m_operation = Operation::ContinueSession;
    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::finished, this, [this, requestId] {
        if (requestId != m_requestId || !m_reply)
            return;
        handleReply(m_reply, Operation::ContinueSession, requestId);
    });
}

void KideAccountController::logout()
{
    if (m_busy)
        return;
    if (m_token.isEmpty()) {
        clearSession(true);
        emit logoutFinished(true, QStringLiteral("已退出本地会话。"));
        return;
    }
    QString error;
    if (!beginRequest(Operation::Logout, &error)) {
        // Local logout must still be possible if the server cannot be reached.
        clearSession(true);
        emit logoutFinished(false, QStringLiteral("已清除本地会话，但服务器未确认撤销。"));
        return;
    }
    QNetworkRequest request = makeRequest(QStringLiteral("/v1/auth/logout"), false, &error);
    if (!error.isEmpty() || !configureSsl(request, &error)) {
        clearSession(true);
        setBusy(false);
        emit logoutFinished(false, QStringLiteral("已清除本地会话，但无法连接服务器确认撤销。"));
        return;
    }
    request.setRawHeader("Authorization", QByteArray("Bearer ") + m_token);
    const quint64 requestId = m_requestId;
    m_operation = Operation::Logout;
    m_reply = m_network->post(request, QByteArray());
    connect(m_reply, &QNetworkReply::finished, this, [this, requestId] {
        if (requestId != m_requestId || !m_reply)
            return;
        QNetworkReply *reply = m_reply;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool serverRevoked = status == 204;
        const QString message = serverRevoked
            ? QStringLiteral("已退出 KIDE 账号。")
            : QStringLiteral("已清除本地会话，但服务器未确认撤销。");
        m_reply = nullptr;
        m_operation = Operation::None;
        clearSession(true);
        setBusy(false);
        reply->deleteLater();
        emit logoutFinished(serverRevoked, message);
    });
}

bool KideAccountController::validateUsername(const QString &value) const
{
    const QByteArray bytes = value.toUtf8();
    if (bytes.size() < 3 || bytes.size() > 32 || bytes.size() != value.size())
        return false;
    if (!isAsciiAlnum(value.at(0)))
        return false;
    for (const QChar ch : value) {
        if (!isAsciiAlnum(ch) && ch != QLatin1Char('.') && ch != QLatin1Char('_')
            && ch != QLatin1Char('-'))
            return false;
    }
    return true;
}

bool KideAccountController::validateEmail(const QString &value) const
{
    return validEmailAddress(value);
}

bool KideAccountController::validatePassword(const QString &value) const
{
    const int bytes = value.toUtf8().size();
    return bytes >= 8 && bytes <= 128;
}

bool KideAccountController::beginRequest(Operation operation, QString *error)
{
    if (m_busy) {
        *error = QStringLiteral("请求正在处理中，请稍候。");
        return false;
    }
    if (!m_config || m_config->baseUrl().isEmpty() || !m_config->valid()) {
        *error = QStringLiteral("未配置有效的 KIDE 账号服务器地址（必须为 HTTPS）。");
        return false;
    }
    m_operation = operation;
    ++m_requestId;
    setBusy(true);
    setLastError({});
    return true;
}

QNetworkRequest KideAccountController::makeRequest(const QString &path, bool json,
                                                   QString *error) const
{
    QString base = m_config ? m_config->baseUrl() : QString();
    if (base.isEmpty()) {
        if (error)
            *error = QStringLiteral("未配置有效的 KIDE 账号服务器地址。");
        return {};
    }
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    const QUrl url(base + path);
    if (!url.isValid() || url.scheme() != QStringLiteral("https")) {
        if (error)
            *error = QStringLiteral("KIDE 账号服务器地址必须使用 HTTPS。");
        return {};
    }
    QNetworkRequest request(url);
    request.setTransferTimeout(kTransferTimeoutMs);
    // Never forward credentials to a different host if a server/proxy redirects.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::SameOriginRedirectPolicy);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("KIDE/0.1"));
    if (json)
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    if (error)
        error->clear();
    return request;
}

bool KideAccountController::configureSsl(QNetworkRequest &request, QString *error) const
{
    if (!QSslSocket::supportsSsl()) {
        if (error)
            *error = QStringLiteral("当前 KIDE 运行环境不支持 TLS。");
        return false;
    }
    QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
    const QString caFile = m_config ? m_config->caFile() : QString();
    if (!caFile.isEmpty()) {
        if (!QFileInfo::exists(caFile)) {
            if (error)
                *error = QStringLiteral("KIDE 服务器 CA 文件不存在。");
            return false;
        }
        const QList<QSslCertificate> certificates = QSslCertificate::fromPath(caFile, QSsl::Pem);
        if (certificates.isEmpty()) {
            if (error)
                *error = QStringLiteral("KIDE 服务器 CA 文件无法解析。");
            return false;
        }
        ssl.addCaCertificates(certificates);
    }
    request.setSslConfiguration(ssl);
    if (error)
        error->clear();
    return true;
}

void KideAccountController::handleReply(QNetworkReply *reply, Operation operation,
                                        quint64 requestId)
{
    if (requestId != m_requestId)
        return;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    QJsonObject root;
    const QJsonDocument document = QJsonDocument::fromJson(body);
    if (document.isObject())
        root = document.object();

    m_reply = nullptr;
    m_operation = Operation::None;
    setBusy(false);

    if (operation == Operation::Login) {
        if (status == 200) {
            const QString token = root.value(QStringLiteral("token")).toString();
            const QJsonObject user = root.value(QStringLiteral("user")).toObject();
            if (!token.isEmpty() && !user.value(QStringLiteral("username")).toString().isEmpty()) {
                const QDateTime expiresAt = QDateTime::fromString(
                    root.value(QStringLiteral("expiresAt")).toString(), Qt::ISODateWithMs);
                parseAndSetUser(user);
                m_token = token.toUtf8();
                m_tokenBaseUrl = m_config->baseUrl();
                m_tokenUsername = user.value(QStringLiteral("username")).toString();
                m_tokenExpiresAt = expiresAt;
                saveToken(m_token, expiresAt);
                setSessionAvailable(true, m_tokenUsername);
                m_loggedIn = true;
                emit sessionChanged();
                emit loginSucceeded();
                startSolvedSync();
                reply->deleteLater();
                return;
            }
        }
        handleFailure(reply, status, root, Operation::Login);
        reply->deleteLater();
        return;
    }

    if (operation == Operation::Register) {
        const QJsonObject user = root.value(QStringLiteral("user")).toObject();
        if (status == 201 && !user.value(QStringLiteral("username")).toString().isEmpty()) {
            const QString username = user.value(QStringLiteral("username")).toString();
            saveLastUsername(username);
            emit registrationSucceeded(username);
            reply->deleteLater();
            return;
        }
        handleFailure(reply, status, root, Operation::Register);
        reply->deleteLater();
        return;
    }

    if (operation == Operation::ContinueSession) {
        if (status == 200) {
            const QJsonObject user = root.value(QStringLiteral("user")).toObject();
            if (!user.value(QStringLiteral("username")).toString().isEmpty()) {
                parseAndSetUser(user);
                m_loggedIn = true;
                setSessionAvailable(true, m_currentUser);
                emit sessionChanged();
                emit loginSucceeded();
                startSolvedSync();
                reply->deleteLater();
                return;
            }
        }
        if (status == 401)
            clearSession(true);
        handleFailure(reply, status, root, Operation::ContinueSession);
        reply->deleteLater();
        return;
    }

    if (operation == Operation::Logout) {
        // Defensive fallback; normally logout has its own reply handler.
        clearSession(true);
        emit logoutFinished(status == 204, QStringLiteral("已退出 KIDE 账号。"));
        reply->deleteLater();
        return;
    }
}

void KideAccountController::handleFailure(QNetworkReply *reply, int status,
                                          const QJsonObject &root, Operation operation)
{
    QString message;
    if (reply->error() != QNetworkReply::NoError && status == 0) {
        message = transportError(reply);
    } else {
        message = serverErrorMessage(status, root);
    }
    setLastError(message);
    if (operation == Operation::Register)
        emit registrationFailed(message);
    else
        emit loginFailed(message);
}

QString KideAccountController::serverErrorMessage(int status, const QJsonObject &root) const
{
    const QJsonObject error = root.value(QStringLiteral("error")).toObject();
    const QString code = error.value(QStringLiteral("code")).toString();
    if (code == QStringLiteral("invalid_credentials"))
        return QStringLiteral("用户名或密码错误。");
    if (code == QStringLiteral("username_taken"))
        return QStringLiteral("该用户名已被使用，请更换用户名。");
    if (code == QStringLiteral("invalid_username"))
        return QStringLiteral("用户名格式不符合要求。");
    if (code == QStringLiteral("invalid_email"))
        return QStringLiteral("电子邮箱格式不正确。");
    if (code == QStringLiteral("invalid_password"))
        return QStringLiteral("密码长度不符合要求。");
    if (code == QStringLiteral("rate_limited"))
        return QStringLiteral("请求过于频繁，请稍后再试。");
    if (code == QStringLiteral("invalid_request"))
        return QStringLiteral("请求格式不正确。");
    if (status == 401)
        return QStringLiteral("登录状态已失效，请重新登录。");
    if (status >= 500)
        return QStringLiteral("KIDE 服务器暂时不可用，请稍后重试。");
    return QStringLiteral("KIDE 返回了无法处理的结果。");
}

QString KideAccountController::transportError(QNetworkReply *reply) const
{
    switch (reply->error()) {
    case QNetworkReply::SslHandshakeFailedError:
        return QStringLiteral("安全连接失败，请检查服务器证书。");
    case QNetworkReply::TimeoutError:
        return QStringLiteral("网络请求超时，请检查网络后重试。");
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::RemoteHostClosedError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::UnknownNetworkError:
        return QStringLiteral("无法连接 KIDE 服务器，请检查网络后重试。");
    default:
        return QStringLiteral("无法连接 KIDE 服务器，请检查网络后重试。");
    }
}

void KideAccountController::parseAndSetUser(const QJsonObject &user)
{
    m_currentUser = user.value(QStringLiteral("username")).toString();
    m_currentUserId = user.value(QStringLiteral("id")).toString();
    m_email = user.value(QStringLiteral("email")).toString();
    m_emailVerified = user.value(QStringLiteral("emailVerified")).toBool(false);
    if (!m_currentUser.isEmpty())
        saveLastUsername(m_currentUser);
    emit sessionChanged();
}

void KideAccountController::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void KideAccountController::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;
    m_lastError = error;
    emit lastErrorChanged();
}

void KideAccountController::setSession(const QString &username, const QString &email,
                                       bool emailVerified)
{
    m_currentUser = username;
    m_email = email;
    m_emailVerified = emailVerified;
    if (!username.isEmpty())
        saveLastUsername(username);
    emit sessionChanged();
}

void KideAccountController::setSessionAvailable(bool available, const QString &username)
{
    const bool changed = m_sessionAvailable != available || m_sessionUsername != username;
    m_sessionAvailable = available;
    m_sessionUsername = username;
    if (changed)
        emit sessionAvailableChanged();
}

void KideAccountController::clearSession(bool clearToken)
{
    resetSolvedState();
    m_token.clear();
    m_tokenBaseUrl.clear();
    m_tokenUsername.clear();
    m_tokenExpiresAt = QDateTime();
    if (clearToken)
        deleteToken();
    m_loggedIn = false;
    m_currentUser.clear();
    m_email.clear();
    m_emailVerified = false;
    setSessionAvailable(false);
    emit sessionChanged();
}

void KideAccountController::saveLastUsername(const QString &username)
{
    m_username = username;
    QSettings settings;
    settings.setValue(QStringLiteral("kideAccount/username"), username);
    settings.remove(QStringLiteral("kideAccount/password"));
    settings.sync();
    emit usernameChanged();
}

void KideAccountController::loadSavedToken()
{
    const QJsonObject record = readTokenRecord();
    if (record.isEmpty())
        return;
    const QString token = record.value(QStringLiteral("token")).toString();
    const QString baseUrl = record.value(QStringLiteral("baseUrl")).toString();
    const QString username = record.value(QStringLiteral("username")).toString();
    const QDateTime expiresAt = QDateTime::fromString(
        record.value(QStringLiteral("expiresAt")).toString(), Qt::ISODateWithMs);
    if (token.isEmpty() || baseUrl.isEmpty() || baseUrl != m_config->baseUrl()
        || (expiresAt.isValid() && expiresAt <= QDateTime::currentDateTimeUtc())) {
        deleteToken();
        return;
    }
    m_token = token.toUtf8();
    m_tokenBaseUrl = baseUrl;
    m_tokenUsername = username;
    m_tokenExpiresAt = expiresAt;
    if (m_username.isEmpty())
        m_username = username;
    setSessionAvailable(true, username);
}

void KideAccountController::saveToken(const QByteArray &token, const QDateTime &expiresAt)
{
#ifdef Q_OS_WIN
    QJsonObject record;
    record.insert(QStringLiteral("version"), kTokenVersion);
    record.insert(QStringLiteral("token"), QString::fromUtf8(token));
    record.insert(QStringLiteral("baseUrl"), m_config->baseUrl());
    record.insert(QStringLiteral("username"), m_tokenUsername);
    record.insert(QStringLiteral("expiresAt"), expiresAt.toUTC().toString(Qt::ISODateWithMs));
    QByteArray blob = QJsonDocument(record).toJson(QJsonDocument::Compact);
    std::wstring target = QString::fromLatin1(kSessionTarget).toStdWString();
    std::wstring user = m_tokenUsername.toStdWString();
    CREDENTIALW credential{};
    credential.Type = CRED_TYPE_GENERIC;
    credential.TargetName = target.data();
    credential.UserName = user.data();
    credential.CredentialBlobSize = static_cast<DWORD>(blob.size());
    credential.CredentialBlob = reinterpret_cast<LPBYTE>(blob.data());
    credential.Persist = CRED_PERSIST_LOCAL_MACHINE;
    CredWriteW(&credential, 0);
    SecureZeroMemory(blob.data(), size_t(blob.size()));
#else
    Q_UNUSED(token);
    Q_UNUSED(expiresAt);
#endif
}

void KideAccountController::deleteToken()
{
#ifdef Q_OS_WIN
    CredDeleteW(reinterpret_cast<LPCWSTR>(QString::fromLatin1(kSessionTarget).utf16()),
                CRED_TYPE_GENERIC, 0);
#endif
}

QJsonObject KideAccountController::readTokenRecord() const
{
#ifdef Q_OS_WIN
    PCREDENTIALW credential = nullptr;
    if (!CredReadW(reinterpret_cast<LPCWSTR>(QString::fromLatin1(kSessionTarget).utf16()),
                   CRED_TYPE_GENERIC, 0, &credential)
        || !credential) {
        return {};
    }
    QJsonObject record;
    if (credential->CredentialBlob && credential->CredentialBlobSize > 0) {
        const QByteArray blob(reinterpret_cast<const char *>(credential->CredentialBlob),
                              int(credential->CredentialBlobSize));
        const QJsonDocument document = QJsonDocument::fromJson(blob);
        if (document.isObject())
            record = document.object();
    }
    CredFree(credential);
    return record;
#else
    return {};
#endif
}
