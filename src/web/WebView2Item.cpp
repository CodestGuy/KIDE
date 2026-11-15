#include "web/WebView2Item.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJSValueList>
#include <QJsonDocument>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QUrl>

#ifdef Q_OS_WIN
#include <windows.h>
#include <objbase.h>
#include <WebView2.h>
#include <string>
#endif

#ifdef Q_OS_WIN

namespace {

using CreateEnvironmentFn = HRESULT (STDMETHODCALLTYPE *)(
    PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions *,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *);

QString hresultText(HRESULT hr)
{
    return QStringLiteral("0x%1").arg(static_cast<quint32>(hr), 8, 16, QLatin1Char('0'));
}

QString fromWide(const wchar_t *text)
{
    return text ? QString::fromWCharArray(text) : QString();
}

std::wstring toWide(const QString &text)
{
    return text.toStdWString();
}

bool isLuoguHost(const QString &host)
{
    const QString lower = host.toLower();
    return lower == QStringLiteral("luogu.com.cn")
        || lower == QStringLiteral("www.luogu.com.cn")
        || lower.endsWith(QStringLiteral(".luogu.com.cn"));
}

} // namespace

class WebView2EnvironmentHandler
    : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler
{
public:
    WebView2EnvironmentHandler(WebView2Item *owner, bool fixedRuntimeAttempt)
        : m_owner(owner), m_fixedRuntimeAttempt(fixedRuntimeAttempt) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Environment *environment) override;
private:
    WebView2Item *m_owner;
    bool m_fixedRuntimeAttempt = false;
};

class WebView2ControllerHandler
    : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler
{
public:
    explicit WebView2ControllerHandler(WebView2Item *owner) : m_owner(owner) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Controller *controller) override;
private:
    WebView2Item *m_owner;
};

class WebView2NavigationHandler : public ICoreWebView2NavigationCompletedEventHandler
{
public:
    explicit WebView2NavigationHandler(WebView2Item *owner) : m_owner(owner) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *,
                                     ICoreWebView2NavigationCompletedEventArgs *args) override;
private:
    WebView2Item *m_owner;
};

class WebView2TitleHandler : public ICoreWebView2DocumentTitleChangedEventHandler
{
public:
    explicit WebView2TitleHandler(WebView2Item *owner) : m_owner(owner) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender, IUnknown *) override;
private:
    WebView2Item *m_owner;
};

class WebView2NewWindowHandler : public ICoreWebView2NewWindowRequestedEventHandler
{
public:
    explicit WebView2NewWindowHandler(WebView2Item *owner) : m_owner(owner) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *,
                                     ICoreWebView2NewWindowRequestedEventArgs *args) override;
private:
    WebView2Item *m_owner;
};

class WebView2NavigationStartingHandler
    : public ICoreWebView2NavigationStartingEventHandler
{
public:
    explicit WebView2NavigationStartingHandler(WebView2Item *owner) : m_owner(owner) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *,
                                     ICoreWebView2NavigationStartingEventArgs *args) override;
private:
    WebView2Item *m_owner;
};

class WebView2SourceChangedHandler : public ICoreWebView2SourceChangedEventHandler
{
public:
    explicit WebView2SourceChangedHandler(WebView2Item *owner) : m_owner(owner) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2SourceChangedEventArgs *) override
    {
        if (sender) {
            LPWSTR uri = nullptr;
            if (SUCCEEDED(sender->get_Source(&uri)) && uri) {
                m_owner->setCurrentUrl(fromWide(uri));
                CoTaskMemFree(uri);
            }
        }
        return S_OK;
    }
private:
    WebView2Item *m_owner;
};

class WebView2CookieHandler : public ICoreWebView2GetCookiesCompletedHandler
{
public:
    explicit WebView2CookieHandler(WebView2Item *owner) : m_owner(owner) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr,
                                      ICoreWebView2CookieList *list) override;
private:
    WebView2Item *m_owner;
};

class WebView2ScriptHandler : public ICoreWebView2ExecuteScriptCompletedHandler
{
public:
    WebView2ScriptHandler(WebView2Item *owner, const QJSValue &callback)
        : m_owner(owner), m_callback(callback) {}
    ULONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **ppv) override
    {
        *ppv = this;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        const ULONG result = --ref;
        if (!result)
            delete this;
        return result;
    }
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, LPCWSTR result) override;
private:
    WebView2Item *m_owner;
    QJSValue m_callback;
};

HRESULT WebView2EnvironmentHandler::Invoke(HRESULT hr, ICoreWebView2Environment *environment)
{
    if (FAILED(hr) || !environment) {
        if (m_fixedRuntimeAttempt && m_owner->retryWithSystemWebView2())
            return S_OK;
        m_owner->setLastError(QStringLiteral("WebView2 环境创建失败：%1").arg(hresultText(hr)));
        m_owner->setAvailable(false);
        if (m_owner->m_hostWindow)
            ShowWindow(static_cast<HWND>(m_owner->m_hostWindow), SW_HIDE);
        return S_OK;
    }
    m_owner->applyEnvironment(environment);
    return S_OK;
}

HRESULT WebView2ControllerHandler::Invoke(HRESULT hr, ICoreWebView2Controller *controller)
{
    if (FAILED(hr) || !controller) {
        m_owner->setLastError(QStringLiteral("WebView2 控制器创建失败：%1").arg(hresultText(hr)));
        m_owner->setAvailable(false);
        if (m_owner->m_hostWindow)
            ShowWindow(static_cast<HWND>(m_owner->m_hostWindow), SW_HIDE);
        return S_OK;
    }
    m_owner->applyController(controller);
    return S_OK;
}

HRESULT WebView2NavigationHandler::Invoke(
    ICoreWebView2 *, ICoreWebView2NavigationCompletedEventArgs *args)
{
    BOOL success = FALSE;
    COREWEBVIEW2_WEB_ERROR_STATUS status = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
    if (args) {
        args->get_IsSuccess(&success);
        args->get_WebErrorStatus(&status);
    }
    m_owner->handleNavigationCompleted(success != FALSE, static_cast<int>(status));
    return S_OK;
}

HRESULT WebView2TitleHandler::Invoke(ICoreWebView2 *sender, IUnknown *)
{
    if (sender) {
        LPWSTR title = nullptr;
        if (SUCCEEDED(sender->get_DocumentTitle(&title)) && title) {
            m_owner->setTitle(fromWide(title));
            CoTaskMemFree(title);
        }
    }
    return S_OK;
}

HRESULT WebView2NewWindowHandler::Invoke(
    ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *args)
{
    if (!args)
        return S_OK;
    LPWSTR uri = nullptr;
    if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
        emit m_owner->newWindowRequested(fromWide(uri));
        CoTaskMemFree(uri);
    }
    args->put_Handled(TRUE);
    return S_OK;
}

HRESULT WebView2NavigationStartingHandler::Invoke(
    ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *args)
{
    if (!args || !m_owner->restrictToLuogu())
        return S_OK;
    LPWSTR uri = nullptr;
    if (FAILED(args->get_Uri(&uri)) || !uri)
        return S_OK;
    const QUrl url = QUrl::fromEncoded(QString::fromWCharArray(uri).toUtf8());
    CoTaskMemFree(uri);
    if (url.scheme() != QStringLiteral("https") || !isLuoguHost(url.host())) {
        args->put_Cancel(TRUE);
        emit m_owner->navigationBlocked(url.toString());
    }
    return S_OK;
}

HRESULT WebView2CookieHandler::Invoke(HRESULT hr,
                                      ICoreWebView2CookieList *list)
{
    QStringList parts;
    if (SUCCEEDED(hr) && list) {
        UINT32 count = 0;
        if (SUCCEEDED(list->get_Count(&count))) {
            for (UINT32 i = 0; i < count; ++i) {
                ICoreWebView2Cookie *cookie = nullptr;
                if (FAILED(list->GetValueAtIndex(i, &cookie)) || !cookie)
                    continue;
                LPWSTR name = nullptr;
                LPWSTR value = nullptr;
                cookie->get_Name(&name);
                cookie->get_Value(&value);
                if (name && value) {
                    parts.append(QString::fromWCharArray(name) + QLatin1Char('=')
                                 + QString::fromWCharArray(value));
                }
                if (name)
                    CoTaskMemFree(name);
                if (value)
                    CoTaskMemFree(value);
                cookie->Release();
            }
        }
    }
    const QString url = m_owner->m_cookieRequestUrl.toString();
    m_owner->m_cookieRequestUrl.clear();
    emit m_owner->cookiesReady(url, parts.join(QStringLiteral("; ")));
    return S_OK;
}

HRESULT WebView2ScriptHandler::Invoke(HRESULT hr, LPCWSTR result)
{
    Q_UNUSED(hr);
    if (m_callback.isCallable()) {
        QJSValueList arguments;
        arguments << (result ? QString::fromWCharArray(result) : QString());
        m_callback.call(arguments);
    }
    return S_OK;
}

#endif // Q_OS_WIN

WebView2Item::WebView2Item(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, false);
    setAcceptedMouseButtons(Qt::NoButton);
    connect(this, &QQuickItem::windowChanged, this, [this] { onWindowChanged(); });
    connect(this, &QQuickItem::visibleChanged, this, [this] { updateVisibility(); });
}

WebView2Item::~WebView2Item()
{
#ifdef Q_OS_WIN
    if (m_controller) {
        auto *controller = static_cast<ICoreWebView2Controller *>(m_controller);
        controller->put_IsVisible(FALSE);
        controller->Close();
        controller->Release();
        m_controller = nullptr;
    }
    if (m_webView) {
        static_cast<ICoreWebView2 *>(m_webView)->Release();
        m_webView = nullptr;
    }
    if (m_environment) {
        static_cast<ICoreWebView2Environment *>(m_environment)->Release();
        m_environment = nullptr;
    }
    if (m_hostWindow)
        DestroyWindow(static_cast<HWND>(m_hostWindow));
    m_hostWindow = nullptr;
    if (m_loader) {
        FreeLibrary(static_cast<HMODULE>(m_loader));
        m_loader = nullptr;
    }
#endif
}

void WebView2Item::setUrl(const QUrl &url)
{
    if (m_url == url)
        return;
    m_url = url;
    m_pendingNavigation = true;
    setLoading(true);
    emit urlChanged();
    if (window() && !m_initialized)
        onWindowChanged();
    navigatePending();
}

void WebView2Item::setHtml(const QString &html)
{
    if (m_html == html)
        return;
    m_html = html;
    emit htmlChanged();
    if (window() && !m_initialized)
        onWindowChanged();
    if (m_webView && !m_url.isValid()) {
        setLoading(true);
        navigatePending();
    }
}

void WebView2Item::setAssetsDirectory(const QString &directory)
{
    if (m_assetsDirectory == directory)
        return;
    m_assetsDirectory = directory;
    emit assetsDirectoryChanged();
}

void WebView2Item::setProfileName(const QString &name)
{
    if (m_profileName == name)
        return;
    m_profileName = name;
    emit profileNameChanged();
}

void WebView2Item::setRestrictToLuogu(bool restrict)
{
    if (m_restrictToLuogu == restrict)
        return;
    m_restrictToLuogu = restrict;
    emit restrictToLuoguChanged();
}

void WebView2Item::componentComplete()
{
    QQuickItem::componentComplete();
    onWindowChanged();
}

void WebView2Item::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    Q_UNUSED(newGeometry);
    Q_UNUSED(oldGeometry);
    requestGeometrySync();
}

void WebView2Item::requestGeometrySync()
{
    // Pointer-driven resizing can produce many geometryChange events per frame.
    // Collapse them into one native HWND/controller update.
    if (m_geometrySyncQueued)
        return;
    m_geometrySyncQueued = true;
    QMetaObject::invokeMethod(this, [this] {
        m_geometrySyncQueued = false;
        syncNativeBounds();
    }, Qt::QueuedConnection);
}

void WebView2Item::onWindowChanged()
{
    if (!window())
        return;
    createHostWindow();
    // Avoid launching an Edge WebView2 process for every hidden problem/login
    // item at startup.  The environment is created when the first URL or HTML
    // document is assigned.
    if (!m_url.isEmpty() || !m_html.isEmpty())
        initializeWebView();
    syncNativeBounds();
}

void WebView2Item::createHostWindow()
{
#ifdef Q_OS_WIN
    if (m_hostWindow || !window())
        return;
    const WId parentId = window()->winId();
    if (!parentId)
        return;
    m_hostWindow = CreateWindowExW(
        0, L"STATIC", L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, 0, 1, 1, reinterpret_cast<HWND>(parentId), nullptr,
        GetModuleHandleW(nullptr), nullptr);
    if (m_hostWindow)
        ShowWindow(static_cast<HWND>(m_hostWindow), SW_HIDE);
#endif
}

void WebView2Item::initializeWebView()
{
#ifdef Q_OS_WIN
    if (m_initialized || !m_hostWindow)
        return;
    m_initialized = true;
    if (QGuiApplication::platformName() == QStringLiteral("offscreen")) {
        setAvailable(false);
        return;
    }

    const QString loaderPath = QDir(QCoreApplication::applicationDirPath())
                                   .filePath(QStringLiteral("WebView2Loader.dll"));
    HMODULE loader = LoadLibraryW(toWide(loaderPath).c_str());
    if (!loader)
        loader = LoadLibraryW(L"WebView2Loader.dll");
    if (!loader) {
        setLastError(QStringLiteral("找不到 WebView2Loader.dll。"));
        setAvailable(false);
        return;
    }
    m_loader = loader;
    createWebViewEnvironment();
#endif
}

void WebView2Item::createWebViewEnvironment()
{
#ifdef Q_OS_WIN
    if (!m_loader)
        return;

    auto create = reinterpret_cast<CreateEnvironmentFn>(
        GetProcAddress(static_cast<HMODULE>(m_loader),
                       "CreateCoreWebView2EnvironmentWithOptions"));
    if (!create) {
        setLastError(QStringLiteral("WebView2Loader.dll 缺少环境创建入口。"));
        setAvailable(false);
        return;
    }

    QDir().mkpath(userDataDirectory());

    const bool fixedRuntimeAttempt = !m_environmentFallbackTried;
    QString browserExecutableFolder;
    if (fixedRuntimeAttempt) {
        const QString runtimeDir = QDir(QCoreApplication::applicationDirPath())
                                       .filePath(QStringLiteral("webview2-runtime"));
        const QString runtimeExe = QDir(runtimeDir).filePath(
            QStringLiteral("msedgewebview2.exe"));
        if (QFileInfo::exists(runtimeExe)) {
            // QDir returns '/' separators.  WebView2's browserExecutableFolder
            // must receive a native Windows path; otherwise some loaders return
            // ERROR_FILE_NOT_FOUND (0x80070002).
            browserExecutableFolder = QDir::toNativeSeparators(runtimeDir);
        }
    }

    if (browserExecutableFolder.isEmpty())
        qunsetenv("WEBVIEW2_BROWSER_EXECUTABLE_FOLDER");

    const std::wstring browserFolder = browserExecutableFolder.toStdWString();
    const std::wstring userDataFolder =
        QDir::toNativeSeparators(userDataDirectory()).toStdWString();
    auto *handler = new WebView2EnvironmentHandler(
        this, !browserExecutableFolder.isEmpty());

    const HRESULT hr = create(
        browserFolder.empty() ? nullptr : browserFolder.c_str(),
        userDataFolder.c_str(), nullptr, handler);
    if (FAILED(hr)) {
        const bool willRetry = !browserExecutableFolder.isEmpty()
            && retryWithSystemWebView2();
        handler->Release();
        if (willRetry)
            return;
        setLastError(QStringLiteral("无法创建 WebView2 环境：%1").arg(hresultText(hr)));
        setAvailable(false);
    }
#endif
}

bool WebView2Item::retryWithSystemWebView2()
{
    if (m_environmentFallbackTried)
        return false;
    m_environmentFallbackTried = true;
    createWebViewEnvironment();
    return true;
}

void WebView2Item::applyEnvironment(void *environment)
{
#ifdef Q_OS_WIN
    auto *env = static_cast<ICoreWebView2Environment *>(environment);
    env->AddRef();
    m_environment = env;
    m_environmentReady = true;
    auto *handler = new WebView2ControllerHandler(this);
    const HRESULT hr = env->CreateCoreWebView2Controller(
        static_cast<HWND>(m_hostWindow), handler);
    if (FAILED(hr)) {
        setLastError(QStringLiteral("无法创建 WebView2 控制器：%1").arg(hresultText(hr)));
        setAvailable(false);
    }
#else
    Q_UNUSED(environment);
#endif
}

void WebView2Item::applyController(void *controller)
{
#ifdef Q_OS_WIN
    auto *ctrl = static_cast<ICoreWebView2Controller *>(controller);
    ctrl->AddRef();
    m_controller = ctrl;
    m_controllerReady = true;
    // The host HWND may already have been positioned before the controller
    // exists.  Force this first controller sync to apply its Bounds, otherwise
    // WebView2 keeps its default viewport and paints a blank/oversized page.
    m_lastNativeX = INT_MIN;
    m_lastNativeY = INT_MIN;
    m_lastNativeW = 0;
    m_lastNativeH = 0;
    ctrl->put_IsVisible(FALSE);
    syncNativeBounds();
    if (FAILED(ctrl->get_CoreWebView2(reinterpret_cast<ICoreWebView2 **>(&m_webView)))
        || !m_webView) {
        setLastError(QStringLiteral("WebView2 核心对象不可用。"));
        setAvailable(false);
        return;
    }
    static_cast<ICoreWebView2 *>(m_webView)->AddRef();
    applyWebView(m_webView);
#endif
}

void WebView2Item::applyWebView(void *webView)
{
#ifdef Q_OS_WIN
    auto *web = static_cast<ICoreWebView2 *>(webView);
    m_webViewReady = true;

    auto *nav = new WebView2NavigationHandler(this);
    web->add_NavigationCompleted(nav, reinterpret_cast<EventRegistrationToken *>(&m_navigationToken));
    auto *title = new WebView2TitleHandler(this);
    web->add_DocumentTitleChanged(title, reinterpret_cast<EventRegistrationToken *>(&m_titleToken));
    auto *newWindow = new WebView2NewWindowHandler(this);
    web->add_NewWindowRequested(newWindow, reinterpret_cast<EventRegistrationToken *>(&m_newWindowToken));
    auto *starting = new WebView2NavigationStartingHandler(this);
    web->add_NavigationStarting(starting, reinterpret_cast<EventRegistrationToken *>(&m_navigationStartingToken));
    auto *source = new WebView2SourceChangedHandler(this);
    web->add_SourceChanged(source, reinterpret_cast<EventRegistrationToken *>(&m_sourceToken));
    LPWSTR initialUri = nullptr;
    if (SUCCEEDED(web->get_Source(&initialUri)) && initialUri) {
        setCurrentUrl(fromWide(initialUri));
        CoTaskMemFree(initialUri);
    }

    if (!m_assetsDirectory.isEmpty() && QDir(m_assetsDirectory).exists()) {
        ICoreWebView2_3 *web3 = nullptr;
        if (SUCCEEDED(web->QueryInterface(IID_ICoreWebView2_3, reinterpret_cast<void **>(&web3)))
            && web3) {
            const std::wstring assetsFolder =
                QDir::toNativeSeparators(m_assetsDirectory).toStdWString();
            const HRESULT mapHr = web3->SetVirtualHostNameToFolderMapping(
                L"kide.local", assetsFolder.c_str(),
                COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
            web3->Release();
            if (FAILED(mapHr)) {
                setLastError(QStringLiteral("无法映射题面资源目录：%1").arg(hresultText(mapHr)));
            }
        }
    }

    updateVisibility();
    emit webViewReady();
    navigatePending();
    if (m_cookieRequestPending)
        requestPendingCookies();
#else
    Q_UNUSED(webView);
#endif
}

void WebView2Item::navigatePending()
{
#ifdef Q_OS_WIN
    if (!m_webViewReady)
        return;
    auto *web = static_cast<ICoreWebView2 *>(m_webView);
    if (m_url.isValid()) {
        m_pendingNavigation = false;
        setLoading(true);
        web->Navigate(toWide(m_url.toString()).c_str());
    } else if (!m_html.isEmpty()) {
        m_pendingNavigation = false;
        setLoading(true);
        web->NavigateToString(toWide(m_html).c_str());
    }
#endif
}

void WebView2Item::syncNativeBounds()
{
#ifdef Q_OS_WIN
    if (!m_hostWindow || !window())
        return;
    const QPointF origin = mapToScene(QPointF(0, 0));
    const qreal dpr = window()->effectiveDevicePixelRatio();
    const int x = qRound(origin.x() * dpr);
    const int y = qRound(origin.y() * dpr);
    const int w = qMax(1, qRound(width() * dpr));
    const int h = qMax(1, qRound(height() * dpr));
    if (x == m_lastNativeX && y == m_lastNativeY
            && w == m_lastNativeW && h == m_lastNativeH) {
        updateVisibility();
        return;
    }
    m_lastNativeX = x;
    m_lastNativeY = y;
    m_lastNativeW = w;
    m_lastNativeH = h;
    SetWindowPos(static_cast<HWND>(m_hostWindow), nullptr, x, y, w, h,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_controller) {
        RECT bounds{0, 0, w, h};
        static_cast<ICoreWebView2Controller *>(m_controller)->put_Bounds(bounds);
    }
    updateVisibility();
#endif
}

void WebView2Item::updateVisibility()
{
#ifdef Q_OS_WIN
    if (!m_hostWindow)
        return;
    const bool visible = isVisible() && width() > 1 && height() > 1
        && window() && window()->isVisible();
    ShowWindow(static_cast<HWND>(m_hostWindow), visible ? SW_SHOW : SW_HIDE);
    if (m_controller)
        static_cast<ICoreWebView2Controller *>(m_controller)->put_IsVisible(visible ? TRUE : FALSE);
#endif
}

void WebView2Item::runJavaScript(const QString &script, const QJSValue &callback)
{
#ifdef Q_OS_WIN
    if (!m_webViewReady) {
        setLastError(QStringLiteral("WebView2 页面尚未准备好。"));
        return;
    }
    auto *handler = new WebView2ScriptHandler(this, callback);
    static_cast<ICoreWebView2 *>(m_webView)->ExecuteScript(
        toWide(script).c_str(), handler);
#else
    Q_UNUSED(script);
    Q_UNUSED(callback);
#endif
}

void WebView2Item::reload()
{
#ifdef Q_OS_WIN
    if (m_webViewReady)
        static_cast<ICoreWebView2 *>(m_webView)->Reload();
#endif
}

void WebView2Item::goBack()
{
#ifdef Q_OS_WIN
    if (!m_webViewReady)
        return;
    BOOL canGoBack = FALSE;
    static_cast<ICoreWebView2 *>(m_webView)->get_CanGoBack(&canGoBack);
    if (canGoBack)
        static_cast<ICoreWebView2 *>(m_webView)->GoBack();
#endif
}

void WebView2Item::raiseToTop()
{
#ifdef Q_OS_WIN
    if (!m_hostWindow)
        return;
    HWND host = static_cast<HWND>(m_hostWindow);
    SetWindowPos(host, HWND_TOP, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    HWND child = GetWindow(host, GW_CHILD);
    while (child) {
        SetWindowPos(child, HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        child = GetWindow(child, GW_HWNDNEXT);
    }
#endif
}

void WebView2Item::navigateTo(const QUrl &url)
{
    m_url = url;
    m_pendingNavigation = true;
    setLoading(true);
    emit urlChanged();
    if (window() && !m_initialized)
        onWindowChanged();
    navigatePending();
}

void WebView2Item::ensureVisible()
{
    syncNativeBounds();
    updateVisibility();
}

void WebView2Item::refreshGeometry()
{
    syncNativeBounds();
}

void WebView2Item::releaseNativeFocus()
{
    // A hidden WebView2 HWND can retain Win32 keyboard focus even after QML
    // hides it.  Return focus to the Qt window so the editor can receive keys.
#ifdef Q_OS_WIN
    if (!window())
        return;
    const HWND parent = reinterpret_cast<HWND>(window()->winId());
    if (parent)
        SetFocus(parent);
#endif
}

void WebView2Item::requestCookies(const QString &url)
{
    m_cookieRequestUrl = QUrl(url);
    m_cookieRequestPending = true;
    if (!m_hostWindow)
        createHostWindow();
    if (!m_initialized) {
        initializeWebView();
        return;
    }
    if (m_webViewReady)
        requestPendingCookies();
}

void WebView2Item::requestPendingCookies()
{
#ifdef Q_OS_WIN
    if (!m_cookieRequestPending || !m_cookieRequestUrl.isValid())
        return;
    m_cookieRequestPending = false;
    if (!m_webViewReady || !m_webView)
        return;
    auto *web = static_cast<ICoreWebView2 *>(m_webView);
    ICoreWebView2_2 *web2 = nullptr;
    if (FAILED(web->QueryInterface(IID_ICoreWebView2_2,
                                   reinterpret_cast<void **>(&web2)))
        || !web2) {
        emit cookiesReady(m_cookieRequestUrl.toString(), QString());
        return;
    }
    ICoreWebView2CookieManager *manager = nullptr;
    if (FAILED(web2->get_CookieManager(&manager)) || !manager) {
        web2->Release();
        emit cookiesReady(m_cookieRequestUrl.toString(), QString());
        return;
    }
    const std::wstring uri = toWide(m_cookieRequestUrl.toString());
    manager->GetCookies(uri.c_str(), new WebView2CookieHandler(this));
    manager->Release();
    web2->Release();
#endif
}

void WebView2Item::focusWebView()
{
#ifdef Q_OS_WIN
    if (m_hostWindow)
        SetFocus(static_cast<HWND>(m_hostWindow));
    if (m_controller) {
        static_cast<ICoreWebView2Controller *>(m_controller)->MoveFocus(
            COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    }
#endif
}

void WebView2Item::clearCookies()
{
#ifdef Q_OS_WIN
    if (!m_webView)
        return;
    ICoreWebView2_2 *web2 = nullptr;
    auto *web = static_cast<ICoreWebView2 *>(m_webView);
    if (FAILED(web->QueryInterface(IID_ICoreWebView2_2, reinterpret_cast<void **>(&web2)))
        || !web2)
        return;
    ICoreWebView2CookieManager *manager = nullptr;
    if (SUCCEEDED(web2->get_CookieManager(&manager)) && manager) {
        manager->DeleteAllCookies();
        manager->Release();
    }
    web2->Release();
#endif
}

void WebView2Item::handleNavigationCompleted(bool success, int errorStatus)
{
    Q_UNUSED(errorStatus);
    setLoading(false);
    m_pendingNavigation = false;
    if (!success) {
        setLastError(QStringLiteral("WebView2 页面加载失败。"));
    }
    emit loadFinished(success, success ? QString() : m_lastError);
}

void WebView2Item::setAvailable(bool available)
{
    if (m_available == available)
        return;
    m_available = available;
    emit availableChanged();
}

void WebView2Item::setLoading(bool loading)
{
    if (m_loading == loading)
        return;
    m_loading = loading;
    emit loadingChanged();
}

void WebView2Item::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;
    m_lastError = error;
    emit lastErrorChanged();
}

void WebView2Item::setTitle(const QString &title)
{
    if (m_title == title)
        return;
    m_title = title;
    emit titleChanged();
}

void WebView2Item::setCurrentUrl(const QString &url)
{
    if (m_currentUrl == url)
        return;
    m_currentUrl = url;
    emit currentUrlChanged();
}

QString WebView2Item::userDataDirectory() const
{
    QString base;

#ifdef Q_OS_WIN
    // ContestIDE stored its profiles under AppData/Roaming/ContestIDE/ContestIDE.
    // Reuse that existing profile when present so Luogu cookies and the saved
    // login session survive the rename.  New installations use KIDE's path.
    const QString roaming = qEnvironmentVariable("APPDATA");
    if (!roaming.isEmpty()) {
        const QString legacy = QDir(roaming).filePath(
            QStringLiteral("ContestIDE/ContestIDE/webview2/") + m_profileName);
        if (QDir(legacy).exists())
            base = legacy;
    }
#endif

    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (base.isEmpty())
            base = QCoreApplication::applicationDirPath() + QStringLiteral("/webview2-data");
        base += QStringLiteral("/webview2/") + m_profileName;
    }

    if (!QDir().mkpath(base)) {
        base = QCoreApplication::applicationDirPath() + QStringLiteral("/webview2-data/")
            + m_profileName;
        QDir().mkpath(base);
    }
    return base;
}
