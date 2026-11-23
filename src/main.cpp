#include "app/AppController.h"
#include "editor/LineNumberGutter.h"
#include "editor/SmartEditController.h"
#include "judge/SampleJudge.h"
#include "account/KideAccountController.h"
#include "account/KideLoginMusicController.h"
#include "account/KideLoginPreferences.h"
#include "account/KideRemoteApiConfig.h"
#include "ac/AcStarAssetManager.h"
#include "ac/AcSettlement.h"
#include "effects/ConfettiQuickItem.h"
#include "luogu/LuoguCaptchaController.h"
#include "oj/SubmissionVerdictModel.h"
#include "oj/OJManager.h"
#include "web/WebView2Item.h"
#include "kstars/KStarClient.h"
#include "kstars/KStarSyncController.h"
#include "topics/TopicSheetService.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QBuffer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include <memory>

namespace {
constexpr auto kApplicationVersion = "1.0.0";

void migrateLegacySettings()
{
    // Keep existing preferences (including the remembered Luogu user) when the
    // application identity changes from the historical ContestIDE namespace to
    // KIDE.  Never overwrite settings that already belong to KIDE.
    QSettings current;
    if (!current.allKeys().isEmpty())
        return;

    QSettings legacy(QStringLiteral("ContestIDE"), QStringLiteral("ContestIDE"));
    const QStringList keys = legacy.allKeys();
    if (keys.isEmpty())
        return;
    for (const QString &key : keys)
        current.setValue(key, legacy.value(key));
    current.sync();
}
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QStringLiteral("KIDE"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("kide.local"));
    QCoreApplication::setApplicationName(QStringLiteral("KIDE"));
    QCoreApplication::setApplicationVersion(QString::fromLatin1(kApplicationVersion));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("KIDE"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/KIDE.png")));

    // WebView2 permits only one browser process per user-data directory.  Two
    // KIDE instances therefore make ProblemSheet, Luogu login/logout and
    // submission fail with ERROR_BUSY (0x800700AA).  Keep one instance per
    // user session; otherwise the second one silently degrades to the plain
    // Markdown fallback and hangs waiting for official pages.
#ifdef Q_OS_WIN
    HANDLE singleInstanceMutex =
        CreateMutexW(nullptr, TRUE, L"Local\\KIDE-SingleInstance");
    if (singleInstanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr,
                    L"KIDE 已经在运行。\n请先关闭另一个 KIDE 窗口，再启动当前测试版。",
                    L"KIDE", MB_OK | MB_ICONINFORMATION);
        CloseHandle(singleInstanceMutex);
        return 0;
    }
#endif

    migrateLegacySettings();

    // A predictable, customisable base style; every visible control is drawn by
    // our own QML components on top of it.
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("KIDE - a minimal Qt Quick IDE for informatics contests"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"),
        QStringLiteral("Save a window screenshot to <file> and quit (used by smoke tests)."),
        QStringLiteral("file"));
    const QCommandLineOption screenshotDelayOption(
        QStringLiteral("screenshot-delay"),
        QStringLiteral("Delay the --screenshot capture by <ms> milliseconds (default 900)."),
        QStringLiteral("ms"), QStringLiteral("900"));
    const QCommandLineOption quitAfterOption(
        QStringLiteral("quit-after"),
        QStringLiteral("Quit automatically after <ms> milliseconds (used by smoke tests)."),
        QStringLiteral("ms"));
    const QCommandLineOption problemOption(
        QStringLiteral("problem"),
        QStringLiteral("Load a Luogu problem at startup, e.g. --problem P1001 (guest mode)."),
        QStringLiteral("problemId"));
    const QCommandLineOption ojAccessOption(
        QStringLiteral("oj-access-dialog"),
        QStringLiteral("Open the OJ access dialog at startup (used by smoke tests)."));
    parser.addOption(screenshotOption);
    parser.addOption(screenshotDelayOption);
    parser.addOption(quitAfterOption);
    const QCommandLineOption webViewProbeOption(
        QStringLiteral("webview2-probe"),
        QStringLiteral("Run the embedded WebView2 diagnostic page (used by smoke tests)."));
    const QCommandLineOption luoguLoginOption(
        QStringLiteral("luogu-login"),
        QStringLiteral("Open the embedded official Luogu login page at startup."));
    const QCommandLineOption ojLogoutOption(
        QStringLiteral("oj-logout"),
        QStringLiteral("Run the real current-OJ logout flow (test only)."));
    const QCommandLineOption luoguSubmitOption(
        QStringLiteral("luogu-submit"),
        QStringLiteral("Open the embedded official submission page for <problemId>."),
        QStringLiteral("problemId"));
    const QCommandLineOption autoPreviewOption(
        QStringLiteral("auto-preview"),
        QStringLiteral("Run the hidden WebView2 fill flow without submitting (test only)."),
        QStringLiteral("problemId"));
    const QCommandLineOption previewRecordOption(
        QStringLiteral("preview-record"),
        QStringLiteral("Read an existing official record in the hidden browser (test only)."),
        QStringLiteral("recordId"));
    const QCommandLineOption captchaDemoOption(
        QStringLiteral("captcha-demo"),
        QStringLiteral("Show the native CAPTCHA window with a generated test image (test only)."));
    const QCommandLineOption inspectRecordOption(
        QStringLiteral("inspect-record"),
        QStringLiteral("Open an official record and show parsed fields (test only)."),
        QStringLiteral("recordId"));
    const QCommandLineOption autoSubmitOption(
        QStringLiteral("auto-submit"),
        QStringLiteral("Invoke the native auto-submit path after startup (test only)."));
    const QCommandLineOption kstarsFixtureOption(
        QStringLiteral("kstars-fixture"),
        QStringLiteral("Open the K-star field with <count> local visual-test records "
                       "(never written to the cloud)."),
        QStringLiteral("count"));
    const QCommandLineOption pinnacleFixtureOption(
        QStringLiteral("pinnacle-fixture"),
        QStringLiteral("Open Pinnacle Road with the local multi-level visual fixture "
                       "(test only; never written to the server)."));
    const QCommandLineOption pinnacleDraftOption(
        QStringLiteral("pinnacle-draft"),
        QStringLiteral("Open Pinnacle Road with the normal local draft tree (test only)."));
    const QCommandLineOption pinnacleHoverOption(
        QStringLiteral("pinnacle-hover"),
        QStringLiteral("Preview a comma-separated Pinnacle Road node path (test only)."),
        QStringLiteral("nodes"));
    const QCommandLineOption pinnacleOpenProblemOption(
        QStringLiteral("pinnacle-open-problem"),
        QStringLiteral("Open a Pinnacle Road problem after the panel preview (test only)."),
        QStringLiteral("problemId"));
    const QCommandLineOption pinnacleCloseAfterOption(
        QStringLiteral("pinnacle-close-after"),
        QStringLiteral("Close Pinnacle Road after <ms> for a return-flow test (test only)."),
        QStringLiteral("ms"));
    const QCommandLineOption musicFadeTestOption(
        QStringLiteral("music-fade-test"),
        QStringLiteral("Fade out the login music after startup (audio smoke test)."));
    const QCommandLineOption musicRestartTestOption(
        QStringLiteral("music-restart-test"),
        QStringLiteral("Fade out then restart the login music (audio smoke test)."));
    const QCommandLineOption acRewardDemoOption(
        QStringLiteral("ac-reward-demo"),
        QStringLiteral("Show the AC lucky-star overlay with <difficulty> 0..8 (test only)."),
        QStringLiteral("difficulty"));
    const QCommandLineOption acRewardDemoRepeatOption(
        QStringLiteral("ac-reward-demo-repeat"),
        QStringLiteral("Use the ACCEPTED wordmark in the AC demo (test only)."));
    const QCommandLineOption acRewardDemoExitProgressOption(
        QStringLiteral("ac-reward-demo-exit-progress"),
        QStringLiteral("Freeze the corner-dismiss mask at a test progress 0..1."),
        QStringLiteral("progress"));
    const QCommandLineOption acRewardDemoDismissOption(
        QStringLiteral("ac-reward-demo-dismiss-delay"),
        QStringLiteral("Auto-dismiss the AC demo after <milliseconds> (test only)."),
        QStringLiteral("milliseconds"));
    const QCommandLineOption acRewardDemoFpsOption(
        QStringLiteral("ac-reward-demo-fps"),
        QStringLiteral("Print frame timing during the AC demo (test only)."));
    const QCommandLineOption acRewardDemoSkinOption(
        QStringLiteral("ac-reward-demo-skin"),
        QStringLiteral("Use a specific paper-star image in the AC demo (test only)."),
        QStringLiteral("source"));
    const QCommandLineOption acRewardDemoPendingOption(
        QStringLiteral("ac-reward-demo-pending"),
        QStringLiteral("Simulate the asynchronous server-confirmed star path (test only)."));
    const QCommandLineOption acRewardDemoKindOption(
        QStringLiteral("ac-reward-demo-kind"),
        QStringLiteral("Announcement kind for the AC demo: plain or special (test only)."),
        QStringLiteral("kind"));
    const QCommandLineOption editorErrorDemoOption(
        QStringLiteral("editor-error-demo"),
        QStringLiteral("Force the abyss editor error tentacle at <line> (test only)."),
        QStringLiteral("line"));
    const QCommandLineOption editorSuccessDemoOption(
        QStringLiteral("editor-success-demo"),
        QStringLiteral("Fire the abyss compile-success edge glow (test only)."));
    parser.addOption(problemOption);
    parser.addOption(ojAccessOption);
    parser.addOption(webViewProbeOption);
    parser.addOption(luoguLoginOption);
    parser.addOption(ojLogoutOption);
    parser.addOption(luoguSubmitOption);
    parser.addOption(autoPreviewOption);
    parser.addOption(previewRecordOption);
    parser.addOption(captchaDemoOption);
    parser.addOption(inspectRecordOption);
    parser.addOption(autoSubmitOption);
    parser.addOption(kstarsFixtureOption);
    parser.addOption(pinnacleFixtureOption);
    parser.addOption(pinnacleDraftOption);
    parser.addOption(pinnacleHoverOption);
    parser.addOption(pinnacleOpenProblemOption);
    parser.addOption(pinnacleCloseAfterOption);
    parser.addOption(musicFadeTestOption);
    parser.addOption(musicRestartTestOption);
    parser.addOption(acRewardDemoOption);
    parser.addOption(acRewardDemoRepeatOption);
    parser.addOption(acRewardDemoExitProgressOption);
    parser.addOption(acRewardDemoDismissOption);
    parser.addOption(acRewardDemoFpsOption);
    parser.addOption(acRewardDemoSkinOption);
    parser.addOption(acRewardDemoPendingOption);
    parser.addOption(acRewardDemoKindOption);
    parser.addOption(editorErrorDemoOption);
    parser.addOption(editorSuccessDemoOption);
    parser.addPositionalArgument(
        QStringLiteral("file"),
        QStringLiteral("C++ source file to open at startup (used by Explorer/Open With)."),
        QStringLiteral("[file]"));
    parser.process(app);

    QString initialFile;
    if (!parser.positionalArguments().isEmpty()) {
        const QString argument = parser.positionalArguments().constFirst();
        initialFile = argument.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)
            ? QUrl(argument).toLocalFile()
            : QFileInfo(argument).absoluteFilePath();
    }

    AppController controller;
    SmartEditController smartEdit;
    OJManager oj;
    SubmissionVerdictModel submissionVerdict;
    SampleJudge localJudge;
    KideRemoteApiConfig remoteApi;
    KideAccountController account(&remoteApi);
    KideLoginPreferences loginPreferences(&remoteApi);
    KideLoginMusicController loginMusic;
    KStarSyncController kstarSync(&account, &remoteApi);
    KStarClient kstarClient(&account, &remoteApi);
    TopicSheetService topicSheets(&account, &remoteApi);
    AcStarAssetManager acStarAssets;
    AcSettlement acSettlement;

    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "App", &controller);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "SmartEdit", &smartEdit);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "OJ", &oj);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "SubmissionVerdict",
                                 &submissionVerdict);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "LocalJudge", &localJudge);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "KideAccount", &account);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "KideLoginPreferences",
                                 &loginPreferences);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "KideLoginMusic", &loginMusic);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "KStarSync", &kstarSync);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "KStars", &kstarClient);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "TopicSheets", &topicSheets);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "AcStarAssets", &acStarAssets);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "AcSettlement", &acSettlement);
    qmlRegisterSingletonInstance("KIDE.Backend", 1, 0, "KideRemoteApi", &remoteApi);
    qmlRegisterType<LineNumberGutter>("KIDE.Widgets", 1, 0, "LineNumberGutter");
    qmlRegisterType<WebView2Item>("KIDE.Web", 1, 0, "WebView2Item");
    qmlRegisterType<ConfettiQuickItem>("KIDE.Effects", 1, 0, "ConfettiField");

    QQmlApplicationEngine engine;
    auto *captchaProvider = new CaptchaImageProvider;
    engine.addImageProvider(QStringLiteral("captcha"), captchaProvider);
    auto *captchaController = new LuoguCaptchaController(captchaProvider, &app);
    engine.rootContext()->setContextProperty(QStringLiteral("CaptchaController"),
                                             captchaController);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);

    if (parser.isSet(webViewProbeOption))
        engine.loadFromModule("KIDE", "WebView2Probe");
    else
        engine.loadFromModule("KIDE", "Main");
    if (engine.rootObjects().isEmpty())
        return 2;

    // QQuickWindow does not automatically inherit the application icon on all
    // Windows styles; apply the same embedded KIDE artwork explicitly.
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
        window->setIcon(app.windowIcon());

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller, &AppController::shutdown);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &loginMusic,
                     &KideLoginMusicController::stopImmediately);
    // The fade is intentionally triggered by KideStartupOverlay only after the
    // watercolor animation reports finished, not directly by loginSucceeded.

    if (parser.isSet(ojAccessOption)) {
        QTimer::singleShot(0, &oj, [&oj] { oj.ensureAccessChoice(); });
    }

    if (parser.isSet(musicFadeTestOption)) {
        QTimer::singleShot(8000, &loginMusic,
                           &KideLoginMusicController::fadeOutAndStop);
    }

    if (parser.isSet(musicRestartTestOption)) {
        QTimer::singleShot(8000, &loginMusic,
                           &KideLoginMusicController::fadeOutAndStop);
        QTimer::singleShot(10000, &loginMusic,
                           &KideLoginMusicController::startForLogin);
    }

    if (parser.isSet(luoguLoginOption)) {
        QTimer::singleShot(0, &oj, [&oj] { oj.beginLogin(); });
    }

    if (parser.isSet(ojLogoutOption)) {
        QTimer::singleShot(1500, &oj, [&oj] { oj.requestLogout(); });
    }

    if (parser.isSet(luoguSubmitOption)) {
        const QString problemId = parser.value(luoguSubmitOption);
        // Diagnostic command-line path: let the positional source document load
        // before taking the submission snapshot.  The normal UI button runs
        // after the document is already loaded and is unaffected by this delay.
        QTimer::singleShot(1200, &oj, [&oj, problemId] {
            oj.requestSubmissionDialog(problemId);
        });
    }

    if (parser.isSet(autoSubmitOption)) {
        QTimer::singleShot(2500, &oj, &OJManager::requestAutoSubmit);
    }

    if (parser.isSet(inspectRecordOption)) {
        const QString recordId = parser.value(inspectRecordOption);
        QTimer::singleShot(1200, &oj, [&oj, recordId] {
            oj.requestRecordInspect(recordId);
        });
    }

    if (parser.isSet(captchaDemoOption)) {
        QTimer::singleShot(1200, &oj, [&oj] {
            QImage image(240, 64, QImage::Format_RGB32);
            image.fill(QColor(QStringLiteral("#EAF7EA")));
            QPainter painter(&image);
            painter.setPen(QColor(QStringLiteral("#1D3B2A")));
            QFont font = painter.font();
            font.setPixelSize(30);
            font.setBold(true);
            painter.setFont(font);
            painter.drawText(image.rect(), Qt::AlignCenter, QStringLiteral("A7K2"));
            painter.end();
            QByteArray bytes;
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "PNG");
            const QString dataUrl = QStringLiteral("data:image/png;base64,")
                + QString::fromLatin1(bytes.toBase64());
            oj.requestCaptchaDemo(dataUrl);
        });
    }

    if (parser.isSet(previewRecordOption)) {
        const QString recordId = parser.value(previewRecordOption);
        QTimer::singleShot(1000, &oj, [&oj, recordId] {
            oj.requestResultPreview(recordId);
        });
    }

    if (parser.isSet(autoPreviewOption)) {
        const QString problemId = parser.value(autoPreviewOption);
        auto previewTriggered = std::make_shared<bool>(false);
        const auto startPreview = [&oj, problemId, previewTriggered] {
            if (*previewTriggered || !oj.isLoggedIn())
                return;
            *previewTriggered = true;
            QTimer::singleShot(600, &oj, [&oj, problemId] {
                oj.requestAutoPreview(problemId);
            });
        };
        QObject::connect(&oj, &OJManager::authChanged, &oj, startPreview);
        QTimer::singleShot(1200, &oj, [&oj, startPreview] {
            if (oj.isLoggedIn())
                startPreview();
            else
                oj.beginLogin();
        });
    }

    if (parser.isSet(problemOption)) {
        const QString problemId = parser.value(problemOption);
        QTimer::singleShot(0, &oj, [&oj, problemId, &parser, &luoguLoginOption] {
            // The normal diagnostic --problem path stays Guest.  When paired
            // with the real login flow it must not overwrite the logged-in
            // state before the official page confirms the session.
            if (!parser.isSet(luoguLoginOption) && !oj.isLoggedIn())
                oj.setGuestMode();
            oj.loadProblem(problemId);
        });
    }

    if (!initialFile.isEmpty()) {
        // Load after the QML window is fully constructed so the editor receives
        // the documentReplaced signal.  This also makes Windows "Open with"
        // and double-clicking a .cpp file work, instead of showing the default
        // template and ignoring the path passed by the shell.
        QTimer::singleShot(0, &controller, [&controller, initialFile] {
            controller.openDocument(QUrl::fromLocalFile(initialFile));
        });
    }

    if (parser.isSet(quitAfterOption)) {
        bool ok = false;
        const int milliseconds = parser.value(quitAfterOption).toInt(&ok);
        if (ok && milliseconds > 0)
            QTimer::singleShot(milliseconds, &app, &QCoreApplication::quit);
    }

    if (parser.isSet(screenshotOption)) {
        const QString path = parser.value(screenshotOption);
        bool delayOk = false;
        const int delay = parser.value(screenshotDelayOption).toInt(&delayOk);
        QTimer::singleShot(delayOk && delay > 0 ? delay : 900, &app, [&engine, &app, path] {
            int exitCode = 0;
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            if (!window) {
                exitCode = 3;
            } else {
                const QImage image = window->grabWindow();
                if (image.isNull() || !image.save(path))
                    exitCode = 3;
            }
            QCoreApplication::exit(exitCode);
        });
    }

    return app.exec();
}
