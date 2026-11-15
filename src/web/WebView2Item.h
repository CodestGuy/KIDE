#pragma once

#include <QJSValue>
#include <QQuickItem>
#include <climits>
#include <QString>
#include <QUrl>

// A real embedded Microsoft Edge WebView2 control hosted as a native child
// window of the QQuickWindow.  Qt WebEngine is not available for the MinGW Qt
// kit used by this build; WebView2 gives us the same capabilities needed for
// official login pages, JavaScript, cookies and the KaTeX problem renderer.
class WebView2Item : public QQuickItem
{
    Q_OBJECT

    Q_PROPERTY(QUrl url READ url WRITE setUrl NOTIFY urlChanged)
    Q_PROPERTY(QString html READ html WRITE setHtml NOTIFY htmlChanged)
    Q_PROPERTY(QString assetsDirectory READ assetsDirectory WRITE setAssetsDirectory
                   NOTIFY assetsDirectoryChanged)
    Q_PROPERTY(QString profileName READ profileName WRITE setProfileName NOTIFY profileNameChanged)
    Q_PROPERTY(bool restrictToLuogu READ restrictToLuogu WRITE setRestrictToLuogu
                   NOTIFY restrictToLuoguChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString currentUrl READ currentUrl NOTIFY currentUrlChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(bool available READ isAvailable NOTIFY availableChanged)

public:
    explicit WebView2Item(QQuickItem *parent = nullptr);
    ~WebView2Item() override;

    QUrl url() const { return m_url; }
    void setUrl(const QUrl &url);
    QString html() const { return m_html; }
    void setHtml(const QString &html);
    QString assetsDirectory() const { return m_assetsDirectory; }
    void setAssetsDirectory(const QString &directory);
    QString profileName() const { return m_profileName; }
    void setProfileName(const QString &name);
    bool restrictToLuogu() const { return m_restrictToLuogu; }
    void setRestrictToLuogu(bool restrict);
    bool isLoading() const { return m_loading; }
    QString title() const { return m_title; }
    QString currentUrl() const { return m_currentUrl; }
    QString lastError() const { return m_lastError; }
    bool isAvailable() const { return m_available; }

    Q_INVOKABLE void runJavaScript(const QString &script, const QJSValue &callback = QJSValue());
    // Read the current WebView2 profile's cookies for one origin without
    // navigating or showing the browser.  Used by the background K-star sync.
    Q_INVOKABLE void requestCookies(const QString &url);
    Q_INVOKABLE void reload();
    Q_INVOKABLE void goBack();
    Q_INVOKABLE void clearCookies();
    // Raise the native HWND above other WebView2 child windows.  QML stacking
    // cannot control native child HWNDs, so a visible verification/login dialog
    // must explicitly raise its host after it is shown.
    Q_INVOKABLE void raiseToTop();
    // Give keyboard/mouse focus to the native browser surface.  Without this,
    // the first click after showing a hidden WebView2 only activates the HWND
    // and is not delivered to the Luogu page.
    Q_INVOKABLE void focusWebView();
    // Force a navigation even if this is the same QUrl that was previously
    // requested.  The actual document may already have navigated to a record
    // page, while m_url still holds the original problem URL.
    Q_INVOKABLE void navigateTo(const QUrl &url);
    // Force the native controller/host to reconcile visibility and bounds after
    // the dialog has just been moved on-screen.  The first show after a hidden
    // CAPTCHA flow otherwise can leave the child HWND hidden/black.
    Q_INVOKABLE void ensureVisible();
    // Re-sync native bounds after a QML ancestor (ProblemSheet) was resized or
    // moved.  Native child HWNDs do not automatically follow a QML reparent.
    Q_INVOKABLE void refreshGeometry();
    // Return Win32 focus to the Qt window after a native browser is hidden.
    Q_INVOKABLE void releaseNativeFocus();

signals:
    void urlChanged();
    void htmlChanged();
    void assetsDirectoryChanged();
    void profileNameChanged();
    void restrictToLuoguChanged();
    void loadingChanged();
    void titleChanged();
    void currentUrlChanged();
    void lastErrorChanged();
    void availableChanged();
    void loadFinished(bool success, const QString &error);
    void navigationBlocked(const QString &url);
    void newWindowRequested(const QString &url);
    void cookiesReady(const QString &url, const QString &cookieHeader);
    void webViewReady();

protected:
    void componentComplete() override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    friend class WebView2EnvironmentHandler;
    friend class WebView2ControllerHandler;
    friend class WebView2NavigationHandler;
    friend class WebView2TitleHandler;
    friend class WebView2NewWindowHandler;
    friend class WebView2NavigationStartingHandler;
    friend class WebView2SourceChangedHandler;
    friend class WebView2ScriptHandler;
    friend class WebView2CookieHandler;

    void initializeWebView();
    void createWebViewEnvironment();
    bool retryWithSystemWebView2();
    void createHostWindow();
    void applyEnvironment(void *environment);
    void applyController(void *controller);
    void applyWebView(void *webView);
    void requestPendingCookies();
    void syncNativeBounds();
    void requestGeometrySync();
    void updateVisibility();
    void navigatePending();
    void setAvailable(bool available);
    void setLoading(bool loading);
    void setLastError(const QString &error);
    void setTitle(const QString &title);
    void setCurrentUrl(const QString &url);
    void handleNavigationCompleted(bool success, int errorStatus);
    void onWindowChanged();
    QString userDataDirectory() const;

    QUrl m_url;
    QString m_html;
    QString m_assetsDirectory;
    QString m_profileName = QStringLiteral("problem");
    bool m_restrictToLuogu = false;
    bool m_loading = false;
    bool m_available = true;
    bool m_initialized = false;
    bool m_environmentFallbackTried = false;
    bool m_environmentReady = false;
    bool m_controllerReady = false;
    bool m_webViewReady = false;
    bool m_pendingNavigation = false;
    bool m_geometrySyncQueued = false;
    int m_lastNativeX = INT_MIN;
    int m_lastNativeY = INT_MIN;
    int m_lastNativeW = 0;
    int m_lastNativeH = 0;
    QString m_title;
    QString m_currentUrl;
    QString m_lastError;
    QUrl m_cookieRequestUrl;
    bool m_cookieRequestPending = false;

    void *m_hostWindow = nullptr; // HWND
    void *m_environment = nullptr; // ICoreWebView2Environment*
    void *m_controller = nullptr; // ICoreWebView2Controller*
    void *m_webView = nullptr; // ICoreWebView2*
    void *m_cookieManager = nullptr;
    void *m_loader = nullptr; // HMODULE
    quint64 m_navigationToken = 0;
    quint64 m_titleToken = 0;
    quint64 m_newWindowToken = 0;
    quint64 m_navigationStartingToken = 0;
    quint64 m_sourceToken = 0;
};
