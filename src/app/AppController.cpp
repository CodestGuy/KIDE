#include "app/AppController.h"

#include "compiler/CompileSettings.h"
#include "editor/CppHighlighter.h"
#include "utility/Palette.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QProcess>
#include <QQuickTextDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextCharFormat>

#include <algorithm>
#include <utility>

namespace {

constexpr qsizetype kConsoleLimitChars = 2 * 1024 * 1024;
constexpr qsizetype kConsoleKeepChars = 1536 * 1024;
constexpr int kEditorFontSizeMin = 8;
constexpr int kEditorFontSizeMax = 36;
constexpr int kEditorFontSizeDefault = 15;

int clampedEditorFontSize(int size)
{
    return std::clamp(size, kEditorFontSizeMin, kEditorFontSizeMax);
}

QStringList editorSettingsFilePaths()
{
    QStringList paths;
    const auto append = [&paths](const QString &path) {
        if (path.isEmpty())
            return;
        const QString normalized = QDir::cleanPath(path);
        if (!paths.contains(normalized, Qt::CaseInsensitive))
            paths.append(normalized);
    };

    // AppLocalDataLocation differs between Low and Medium integrity launches
    // (LocalLow versus Local).  Keep mirrors in both locations and choose the
    // newest valid one when loading, so changing integrity cannot lose the
    // editor preference.
    append(QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
               .filePath(QStringLiteral("settings.ini")));
    append(QDir(qEnvironmentVariable("LOCALAPPDATA"))
               .filePath(QStringLiteral("KIDE/KIDE/settings.ini")));
    append(QDir(qEnvironmentVariable("APPDATA"))
               .filePath(QStringLiteral("KIDE/KIDE/settings.ini")));
    append(QDir(qEnvironmentVariable("USERPROFILE"))
               .filePath(QStringLiteral("AppData/LocalLow/KIDE/KIDE/settings.ini")));
    return paths;
}

int loadEditorFontSize()
{
    int value = kEditorFontSizeDefault;
    QDateTime newest;
    for (const QString &path : editorSettingsFilePaths()) {
        const QFileInfo info(path);
        if (!info.exists())
            continue;
        QSettings settings(path, QSettings::IniFormat);
        if (!settings.contains(QStringLiteral("editor/fontSize")))
            continue;
        const QDateTime modified = info.lastModified();
        if (!newest.isValid() || modified > newest) {
            newest = modified;
            value = settings.value(QStringLiteral("editor/fontSize"),
                                   kEditorFontSizeDefault).toInt();
        }
    }
    return clampedEditorFontSize(value);
}

QString localPathFromUrl(const QUrl &url)
{
    if (url.isLocalFile())
        return url.toLocalFile();
    const QString text = url.toString();
    if (text.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive))
        return QUrl(text).toLocalFile();
    return text;
}

QString chooseMonoFont()
{
    static const QStringList preferred = {
        QStringLiteral("Cascadia Code"),
        QStringLiteral("Cascadia Mono"),
        QStringLiteral("Consolas"),
        QStringLiteral("DejaVu Sans Mono"),
        QStringLiteral("Liberation Mono"),
        QStringLiteral("Courier New"),
    };
    for (const QString &family : preferred) {
        if (QFontDatabase::hasFamily(family))
            return family;
    }
    return QStringLiteral("Consolas");
}

QString sanitizedBaseName(const QString &name)
{
    static const QRegularExpression invalid(QStringLiteral("[\\\\/:*?\"<>|\\s]+"));
    QString result = name;
    result.replace(invalid, QStringLiteral("_"));
    result = result.left(64);
    return result.isEmpty() ? QStringLiteral("main") : result;
}

} // namespace

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_monoFontFamily(chooseMonoFont())
{
    m_editorFontSize = loadEditorFontSize();
    m_statusMessage = QStringLiteral("就绪");

    connect(&m_document, &DocumentManager::contentReplaced, this, [this](const QString &text) {
        emit contentReplaced(text);
        emit documentChanged();
        emit saveDialogDefaultsChanged();
    });
    connect(&m_document, &DocumentManager::filePathChanged, this, &AppController::documentChanged);
    connect(&m_document, &DocumentManager::filePathChanged, this,
            &AppController::saveDialogDefaultsChanged);
    connect(&m_document, &DocumentManager::modifiedChanged, this, &AppController::documentChanged);
    connect(&m_document, &DocumentManager::revisionChanged, this, [this] { updateBuildFresh(); });

    connect(&m_toolchain, &ToolchainLocator::toolchainChanged, this, [this] {
        m_compiler.setCompilerPath(m_toolchain.compilerPath());
        m_runner.setRuntimeBinDirectory(
            m_toolchain.compilerPath().isEmpty()
                ? QString()
                : QFileInfo(m_toolchain.compilerPath()).absolutePath());
        emit toolchainChanged();
        if (!m_toolchain.isAvailable() && m_statusMessage == QStringLiteral("就绪")) {
            setStatusMessage(QStringLiteral(
                "未找到可用的 g++.exe，请点击状态栏中的编译器状态进行配置。"));
        }
    });
    m_compiler.setCompilerPath(m_toolchain.compilerPath());
    if (!m_toolchain.compilerPath().isEmpty())
        m_runner.setRuntimeBinDirectory(QFileInfo(m_toolchain.compilerPath()).absolutePath());

    connect(&m_compiler, &CompilerManager::compileStarted, this, [this](const QString &command) {
        appendConsole(QStringLiteral("$ %1\n").arg(command), ConsoleStyle::Info);
    });
    connect(&m_compiler, &CompilerManager::outputReceived, this,
            &AppController::appendCompilerOutput);
    connect(&m_compiler, &CompilerManager::finished, this, &AppController::handleCompileFinished);

    connect(&m_runner, &ProcessRunner::stateChanged, this, &AppController::runStateChanged);
    connect(&m_runner, &ProcessRunner::started, this, [this] {
        appendConsole(QStringLiteral("程序已启动。\n"), ConsoleStyle::Info);
        setStatusMessage(QStringLiteral("程序正在运行，可在下方输入数据。"));
    });
    connect(&m_runner, &ProcessRunner::outputReceived, this,
            [this](const QString &text, bool isError) {
                appendConsole(text, isError ? ConsoleStyle::Error : ConsoleStyle::Output);
            });
    connect(&m_runner, &ProcessRunner::inputRejected, this, [this](const QString &reason) {
        setStatusMessage(reason);
    });
    connect(&m_runner, &ProcessRunner::startFailed, this, [this](const QString &detail) {
        reportError(detail);
    });
    connect(&m_runner, &ProcessRunner::finished, this, &AppController::handleRunFinished);
}

AppController::~AppController()
{
    shutdown();
}

QString AppController::cppStandard() const
{
    return CompileSettings::standardName();
}

bool AppController::isDirectoryWritable(const QString &directory) const
{
    const QFileInfo info(directory);
    if (!info.isDir())
        return false;

    // QFileInfo::isWritable() is not reliable for ACL-protected Windows
    // directories, so probe with an actual temporary file.  This runs only
    // when a file dialog is opened or a save is requested.
    QTemporaryFile probe(QDir(directory).filePath(
        QStringLiteral(".kide-write-probe-XXXXXX.tmp")));
    return probe.open();
}

QString AppController::defaultSaveDirectory() const
{
    const QString documents =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString base = documents.isEmpty() ? QDir::homePath() : documents;
    const QString preferred = QDir(base).filePath(QStringLiteral("KIDE"));

    if (QDir().mkpath(preferred) && isDirectoryWritable(preferred))
        return preferred;
    if (isDirectoryWritable(base))
        return base;

    const QString appData =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString fallback = QDir(appData).filePath(QStringLiteral("saved"));
    if (QDir().mkpath(fallback) && isDirectoryWritable(fallback))
        return fallback;

    // Some managed/sandboxed launch environments deny Documents and AppData
    // even for the current user.  A visible folder next to the application is
    // still writable in that case and is much friendlier than %TEMP%.
    const QString appSaved =
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("saved"));
    if (QDir().mkpath(appSaved) && isDirectoryWritable(appSaved))
        return QDir(appSaved).absolutePath();

    const QString projectSaved =
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("../saved"));
    if (QDir().mkpath(projectSaved) && isDirectoryWritable(projectSaved))
        return QFileInfo(projectSaved).absoluteFilePath();

    return QDir::tempPath();
}

QUrl AppController::saveDialogFolder() const
{
    if (m_document.hasPath()) {
        const QString path = m_document.filePath();
        const QString directory = QFileInfo(path).absolutePath();
        if (isDirectoryWritable(directory)
            && (!QFileInfo::exists(path) || QFileInfo(path).isWritable())) {
            return QUrl::fromLocalFile(directory);
        }
    }
    return QUrl::fromLocalFile(defaultSaveDirectory());
}

QUrl AppController::saveDialogFile() const
{
    if (m_document.hasPath()) {
        const QString path = m_document.filePath();
        const QString directory = QFileInfo(path).absolutePath();
        if (isDirectoryWritable(directory)
            && (!QFileInfo::exists(path) || QFileInfo(path).isWritable())) {
            return QUrl::fromLocalFile(path);
        }
    }
    return QUrl::fromLocalFile(
        QDir(defaultSaveDirectory()).filePath(m_document.fileName()));
}

void AppController::setEditorFontSize(int size)
{
    const int clamped = clampedEditorFontSize(size);
    if (m_editorFontSize == clamped)
        return;
    m_editorFontSize = clamped;
    for (const QString &path : editorSettingsFilePaths()) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSettings settings(path, QSettings::IniFormat);
        settings.setValue(QStringLiteral("editor/fontSize"), m_editorFontSize);
        settings.sync();
    }
    emit editorFontSizeChanged();
}

QUrl AppController::openDialogFolder() const
{
    if (m_document.hasPath()) {
        const QString directory = QFileInfo(m_document.filePath()).absolutePath();
        if (QFileInfo(directory).isDir())
            return QUrl::fromLocalFile(directory);
    }
    return QUrl::fromLocalFile(defaultSaveDirectory());
}

bool AppController::isCurrentSaveTargetWritable() const
{
    if (!m_document.hasPath())
        return false;
    const QString path = m_document.filePath();
    if (!isDirectoryWritable(QFileInfo(path).absolutePath()))
        return false;
    return !QFileInfo::exists(path) || QFileInfo(path).isWritable();
}

QString AppController::compileStatusText() const
{
    if (m_compileInProgress)
        return QStringLiteral("编译中…");
    if (m_compileCanceled)
        return QStringLiteral("编译已取消");
    if (m_compileFailed)
        return QStringLiteral("编译失败");
    if (m_compileSucceeded) {
        if (m_buildFresh) {
            return m_compileElapsedMs > 0
                ? QStringLiteral("编译成功 · %1 ms").arg(m_compileElapsedMs)
                : QStringLiteral("编译成功");
        }
        return QStringLiteral("编译成功（已过期）");
    }
    return QStringLiteral("未编译");
}

QString AppController::compileStateKey() const
{
    if (m_compileInProgress)
        return QStringLiteral("compiling");
    if (m_compileCanceled)
        return QStringLiteral("canceled");
    if (m_compileFailed)
        return QStringLiteral("failed");
    if (m_compileSucceeded)
        return QStringLiteral("success");
    return QStringLiteral("idle");
}

QString AppController::runStatusText() const
{
    switch (m_runner.state()) {
    case ProcessRunner::Starting:
        return QStringLiteral("启动中");
    case ProcessRunner::Running:
        return QStringLiteral("运行中");
    case ProcessRunner::Finished:
        return m_runner.exitCode() == 0
            ? QStringLiteral("已结束")
            : QStringLiteral("已结束（退出码 %1）").arg(m_runner.exitCode());
    case ProcessRunner::Failed:
        return QStringLiteral("异常结束");
    case ProcessRunner::Stopped:
        return QStringLiteral("已停止");
    case ProcessRunner::Idle:
    default:
        return QStringLiteral("未运行");
    }
}

QString AppController::runStateKey() const
{
    switch (m_runner.state()) {
    case ProcessRunner::Starting:
        return QStringLiteral("starting");
    case ProcessRunner::Running:
        return QStringLiteral("running");
    case ProcessRunner::Finished:
        return QStringLiteral("finished");
    case ProcessRunner::Failed:
        return QStringLiteral("failed");
    case ProcessRunner::Stopped:
        return QStringLiteral("stopped");
    case ProcessRunner::Idle:
    default:
        return QStringLiteral("idle");
    }
}

QString AppController::compilerStatusText() const
{
    if (!m_toolchain.isAvailable())
        return QStringLiteral("编译器：未找到（点击配置）");
    const QString version = m_toolchain.version();
    return version.isEmpty() ? QStringLiteral("g++ 就绪")
                             : QStringLiteral("g++ %1").arg(version);
}

void AppController::setStatusMessage(const QString &message)
{
    if (m_statusMessage == message)
        return;
    m_statusMessage = message;
    emit statusMessageChanged();
}

void AppController::reportError(const QString &message)
{
    setStatusMessage(message);
    appendConsole(message + QLatin1Char('\n'), ConsoleStyle::Error);
    emit notificationRequested(message, true);
}

void AppController::updateBuildFresh()
{
    const bool fresh = m_buildSuccess && m_buildRevision == m_document.revision()
        && !m_executablePath.isEmpty();
    if (fresh == m_buildFresh)
        return;
    m_buildFresh = fresh;
    emit buildFreshChanged();
    emit compileStateChanged();
}

QTextDocument *AppController::consoleDocument() const
{
    if (!m_consoleDocument)
        return nullptr;
    return m_consoleDocument->textDocument();
}

void AppController::renderConsoleText(const QString &text, ConsoleStyle style)
{
    QTextDocument *document = consoleDocument();
    if (!document)
        return;

    QTextCharFormat format;
    switch (style) {
    case ConsoleStyle::Error:
        format.setForeground(Palette::fromHex(Palette::kError));
        break;
    case ConsoleStyle::Success:
        format.setForeground(Palette::fromHex(Palette::kSuccess));
        break;
    case ConsoleStyle::Warning:
        format.setForeground(Palette::fromHex(Palette::kWarning));
        break;
    case ConsoleStyle::Input:
        format.setForeground(Palette::fromHex(Palette::kAccent));
        break;
    case ConsoleStyle::Info:
        format.setForeground(Palette::fromHex(Palette::kTextSecondary));
        break;
    case ConsoleStyle::Section:
        format.setForeground(Palette::fromHex(Palette::kAccent));
        format.setFontWeight(QFont::DemiBold);
        break;
    case ConsoleStyle::Output:
        format.setForeground(Palette::fromHex(Palette::kTextPrimary));
        break;
    }

    QTextCursor cursor(document);
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(text, format);
}

void AppController::trimConsoleDocumentToKeep()
{
    QTextDocument *document = consoleDocument();
    if (!document)
        return;
    const int excess = document->characterCount() - static_cast<int>(kConsoleKeepChars);
    if (excess <= 0)
        return;
    QTextCursor cursor(document);
    cursor.setPosition(0);
    cursor.setPosition(excess, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
}

void AppController::markConsoleTruncated()
{
    if (m_consoleTruncated)
        return;
    m_consoleTruncated = true;
    emit consoleTruncatedChanged();

    const QString notice = QStringLiteral(
        "\n[提示] 控制台保留内容已达 2 MiB 上限，较早的输出已被丢弃。\n");
    m_consoleText.prepend(notice);
    if (QTextDocument *document = consoleDocument()) {
        QTextCharFormat format;
        format.setForeground(Palette::fromHex(Palette::kWarning));
        QTextCursor cursor(document);
        cursor.movePosition(QTextCursor::Start);
        cursor.insertText(notice, format);
    }
}

void AppController::trimConsoleFor(int incomingCharacters)
{
    QTextDocument *document = consoleDocument();
    const qsizetype docChars = document ? document->characterCount() : 0;
    if (m_consoleText.size() + incomingCharacters <= kConsoleLimitChars
        && docChars + incomingCharacters <= kConsoleLimitChars) {
        return;
    }

    if (m_consoleText.size() > kConsoleKeepChars)
        m_consoleText.remove(0, m_consoleText.size() - kConsoleKeepChars);
    trimConsoleDocumentToKeep();
    markConsoleTruncated();
}

void AppController::appendConsole(const QString &text, ConsoleStyle style)
{
    if (text.isEmpty())
        return;

    QString content = text;
    bool dropped = false;
    if (content.size() > kConsoleLimitChars) {
        content = content.right(kConsoleKeepChars);
        dropped = true;
    }

    trimConsoleFor(static_cast<int>(content.size()));
    renderConsoleText(content, style);
    m_consoleText.append(content);

    if (m_consoleText.size() > kConsoleLimitChars) {
        m_consoleText.remove(0, m_consoleText.size() - kConsoleKeepChars);
        trimConsoleDocumentToKeep();
        dropped = true;
    }
    if (dropped)
        markConsoleTruncated();

    emit consoleTextChanged();
    emit consoleAppended();
}

void AppController::ensureConsoleNewline()
{
    if (!m_consoleText.isEmpty() && !m_consoleText.endsWith(QLatin1Char('\n')))
        appendConsole(QStringLiteral("\n"), ConsoleStyle::Output);
}

void AppController::appendCompilerOutput(const QString &text)
{
    ConsoleStyle style = ConsoleStyle::Info;
    if (text.contains(QStringLiteral("error:"), Qt::CaseInsensitive))
        style = ConsoleStyle::Error;
    else if (text.contains(QStringLiteral("warning:"), Qt::CaseInsensitive))
        style = ConsoleStyle::Warning;
    appendConsole(text, style);
}

void AppController::attachEditor(QQuickTextDocument *document)
{
    m_editorDocument = document;
    if (m_highlighter) {
        m_highlighter->setDocument(nullptr);
        m_highlighter->deleteLater();
        m_highlighter = nullptr;
    }
    if (document && document->textDocument()) {
        m_highlighter = new CppHighlighter(document->textDocument());
        m_highlighter->setParent(document->textDocument());
    }
}

void AppController::attachConsole(QQuickTextDocument *document)
{
    m_consoleDocument = document;
    QTextDocument *textDocument = consoleDocument();
    if (!textDocument)
        return;

    textDocument->setUndoRedoEnabled(false);
    textDocument->clear();
    if (!m_consoleText.isEmpty())
        renderConsoleText(m_consoleText, ConsoleStyle::Output);
}

void AppController::clearConsole()
{
    m_consoleText.clear();
    if (m_consoleTruncated) {
        m_consoleTruncated = false;
        emit consoleTruncatedChanged();
    }
    if (QTextDocument *document = consoleDocument())
        document->clear();
    emit consoleTextChanged();
    emit consoleCleared();
}

void AppController::resetForDocumentReplacement()
{
    m_buildSuccess = false;
    m_buildRevision = 0;
    m_executablePath.clear();
    m_compileInProgress = false;
    m_compileSucceeded = false;
    m_compileFailed = false;
    m_compileCanceled = false;
    m_compileElapsedMs = 0;
    m_compileDisplayName.clear();
    m_runAfterCompile = false;
    m_runWorkingDirectory.clear();
    m_buildFresh = false;

    emit buildFreshChanged();
    emit compileStateChanged();
    emit runStateChanged();
    clearConsole();
}

bool AppController::ensureSession()
{
    if (m_sessionDir && m_sessionDir->isValid()) {
        QDir().mkpath(m_buildDir);
        QDir().mkpath(m_workDir);
        QDir().mkpath(m_snapshotDir);
        return true;
    }

    const QString pattern = QDir::tempPath() + QStringLiteral("/KIDE-XXXXXX");
    m_sessionDir = std::make_unique<QTemporaryDir>(pattern);
    if (!m_sessionDir->isValid()) {
        m_sessionDir.reset();
        reportError(QStringLiteral("无法创建临时工作目录（%1）。").arg(QDir::tempPath()));
        return false;
    }
    m_sessionDir->setAutoRemove(true);
    m_buildDir = m_sessionDir->filePath(QStringLiteral("build"));
    m_workDir = m_sessionDir->filePath(QStringLiteral("work"));
    m_snapshotDir = m_sessionDir->filePath(QStringLiteral("src"));

    if (!QDir().mkpath(m_buildDir) || !QDir().mkpath(m_workDir)
        || !QDir().mkpath(m_snapshotDir)) {
        reportError(QStringLiteral("无法创建临时工作目录结构。"));
        m_sessionDir.reset();
        return false;
    }
    return true;
}

void AppController::pruneBuildOutputs()
{
    if (m_buildDir.isEmpty())
        return;
    const QDir directory(m_buildDir);
    const QFileInfoList entries = directory.entryInfoList(
        {QStringLiteral("*.exe")}, QDir::Files | QDir::NoDotAndDotDot);
    for (const QFileInfo &entry : entries) {
        if (entry.absoluteFilePath() == m_executablePath)
            continue;
        QFile::remove(entry.absoluteFilePath());
    }
}

QString AppController::snapshotBaseName() const
{
    if (m_document.hasPath())
        return sanitizedBaseName(QFileInfo(m_document.filePath()).completeBaseName());
    return QStringLiteral("main");
}

void AppController::handleMissingCompiler()
{
    m_compileInProgress = false;
    m_compileSucceeded = false;
    m_compileFailed = true;
    m_compileCanceled = false;
    m_compileElapsedMs = 0;
    m_buildSuccess = false;
    m_buildFresh = false;
    m_runAfterCompile = false;

    clearConsole();
    appendConsole(QStringLiteral("=== 编译 ===\n"), ConsoleStyle::Section);
    emit compileStateChanged();
    emit buildFreshChanged();
    reportError(QStringLiteral(
        "未找到可用的 g++.exe。请安装 MinGW-w64，或点击状态栏中的编译器状态手动选择 g++.exe。"));
}

void AppController::failCompile(const QString &message)
{
    m_compileInProgress = false;
    m_compileSucceeded = false;
    m_compileFailed = true;
    m_compileCanceled = false;
    m_buildSuccess = false;
    m_buildFresh = false;
    m_runAfterCompile = false;
    emit compileStateChanged();
    emit buildFreshChanged();
    reportError(message);
}

void AppController::startCompile(bool autoRun)
{
    if (m_compileInProgress)
        return;

    m_runAfterCompile = autoRun;

    if (!QFileInfo(m_toolchain.compilerPath()).isExecutable()
        || !m_toolchain.isAvailable()) {
        handleMissingCompiler();
        return;
    }

    if (!ensureSession()) {
        failCompile(QStringLiteral("无法准备临时编译目录。"));
        return;
    }

    pruneBuildOutputs();

    const QString base = snapshotBaseName();
    const QString sourceName = base + QStringLiteral(".cpp");
    const QString sourcePath = QDir(m_snapshotDir).filePath(sourceName);

    QSaveFile sourceFile(sourcePath);
    if (!sourceFile.open(QIODevice::WriteOnly)) {
        failCompile(QStringLiteral("无法写入编译快照：%1").arg(sourceFile.errorString()));
        return;
    }
    const QByteArray sourceBytes = m_document.sourceText().toUtf8();
    if (sourceFile.write(sourceBytes) != sourceBytes.size() || !sourceFile.commit()) {
        failCompile(QStringLiteral("无法写入编译快照：%1").arg(sourceFile.errorString()));
        return;
    }

    QString outputName = QStringLiteral("%1-r%2-%3.exe")
                             .arg(base)
                             .arg(m_document.revision())
                             .arg(++m_compileSerial);
    const QString outputPath = QDir(m_buildDir).filePath(outputName);

    QStringList extraArguments;
    if (m_document.hasPath()) {
        const QString sourceDirectory = QFileInfo(m_document.filePath()).absolutePath();
        extraArguments << (QStringLiteral("-I") + QDir::toNativeSeparators(sourceDirectory));
    }

    m_compileInProgress = true;
    m_compileSucceeded = false;
    m_compileFailed = false;
    m_compileCanceled = false;
    m_compileElapsedMs = 0;
    m_compileDisplayName = m_document.fileName();
    m_buildSuccess = false;
    m_executablePath.clear();
    updateBuildFresh();
    emit compileStateChanged();

    clearConsole();
    appendConsole(QStringLiteral("=== 编译 ===\n"), ConsoleStyle::Section);
    appendConsole(QStringLiteral("源文件：%1（修订 %2）\n")
                      .arg(m_compileDisplayName)
                      .arg(m_document.revision()),
                  ConsoleStyle::Info);

    CompileRequest request;
    request.workingDirectory = m_snapshotDir;
    request.sourceFileName = sourceName;
    request.outputFilePath = outputPath;
    request.extraArguments = extraArguments;
    request.documentRevision = m_document.revision();

    setStatusMessage(QStringLiteral("正在编译…"));
    if (!m_compiler.compile(request)) {
        failCompile(QStringLiteral("无法启动编译：已有编译进程正在运行。"));
        return;
    }
}

void AppController::handleCompileFinished(bool success, quint64 revision,
                                          const QString &executablePath,
                                          const QString &summary, int elapsedMs)
{
    m_compileInProgress = false;
    m_compileElapsedMs = elapsedMs;
    m_compileSucceeded = success;
    m_compileFailed = !success && !summary.contains(QStringLiteral("取消"));
    m_compileCanceled = !success && summary.contains(QStringLiteral("取消"));

    if (success) {
        m_buildSuccess = true;
        m_buildRevision = revision;
        m_executablePath = executablePath;
        ensureConsoleNewline();
        appendConsole(QStringLiteral("编译成功，用时 %1 ms。\n").arg(elapsedMs),
                      ConsoleStyle::Success);
    } else {
        m_buildSuccess = false;
        m_executablePath.clear();
        const ConsoleStyle style = m_compileCanceled ? ConsoleStyle::Warning
                                                      : ConsoleStyle::Error;
        if (!summary.isEmpty()) {
            ensureConsoleNewline();
            appendConsole(summary + QLatin1Char('\n'), style);
        }
    }

    updateBuildFresh();
    emit compileStateChanged();

    const bool autoRunRequested = m_runAfterCompile;
    m_runAfterCompile = false;

    if (success) {
        setStatusMessage(QStringLiteral("编译成功，用时 %1 ms。").arg(elapsedMs));
        if (autoRunRequested) {
            if (m_document.revision() == revision) {
                launchProgram();
            } else {
                appendConsole(
                    QStringLiteral("[提示] 源代码在编译期间已被修改，已取消自动运行，请重新运行。\n"),
                    ConsoleStyle::Warning);
                setStatusMessage(QStringLiteral("源代码在编译期间已修改，已取消自动运行。"));
            }
        }
    } else {
        setStatusMessage(m_compileCanceled ? QStringLiteral("编译已取消。")
                                           : QStringLiteral("编译失败，请查看编译信息。"));
    }
}

void AppController::compile()
{
    if (m_runner.isRunning()) {
        setStatusMessage(QStringLiteral("程序正在运行，请先停止程序再编译。"));
        return;
    }
    if (m_compileInProgress) {
        setStatusMessage(QStringLiteral("正在编译，请稍候…"));
        return;
    }
    startCompile(false);
}

void AppController::run()
{
    if (m_runner.isRunning()) {
        stop();
        return;
    }
    if (m_compileInProgress) {
        m_runAfterCompile = true;
        setStatusMessage(QStringLiteral("正在编译，编译成功后会自动运行。"));
        return;
    }
    if (m_buildFresh) {
        launchProgram();
        return;
    }
    startCompile(true);
}

void AppController::stop()
{
    if (m_compileInProgress) {
        m_runAfterCompile = false;
        setStatusMessage(QStringLiteral("正在取消编译…"));
        m_compiler.cancel();
        return;
    }
    if (m_runner.isRunning()) {
        setStatusMessage(QStringLiteral("正在停止程序…"));
        appendConsole(QStringLiteral("[操作] 正在停止程序…\n"), ConsoleStyle::Warning);
        m_runner.stop();
        return;
    }
    setStatusMessage(QStringLiteral("当前没有正在运行的编译或程序。"));
}

void AppController::launchProgram()
{
    if (m_executablePath.isEmpty() || !QFileInfo(m_executablePath).isExecutable()) {
        m_buildSuccess = false;
        updateBuildFresh();
        reportError(QStringLiteral("可执行文件不存在，请重新编译。"));
        return;
    }

    QString workingDirectory;
    if (m_document.hasPath())
        workingDirectory = QFileInfo(m_document.filePath()).absolutePath();
    if (workingDirectory.isEmpty() || !QDir(workingDirectory).exists()) {
        if (!ensureSession()) {
            reportError(QStringLiteral("无法准备程序运行目录。"));
            return;
        }
        workingDirectory = m_workDir;
    }

    m_runWorkingDirectory = workingDirectory;
    m_runner.setRuntimeBinDirectory(
        m_toolchain.compilerPath().isEmpty()
            ? QString()
            : QFileInfo(m_toolchain.compilerPath()).absolutePath());

    appendConsole(QStringLiteral("\n=== 运行 %1 ===\n")
                      .arg(QFileInfo(m_executablePath).fileName()),
                  ConsoleStyle::Section);
    appendConsole(QStringLiteral("工作目录：%1\n").arg(QDir::toNativeSeparators(workingDirectory)),
                  ConsoleStyle::Info);

    if (!m_runner.start(m_executablePath, {}, workingDirectory)) {
        reportError(m_runner.detail().isEmpty()
                        ? QStringLiteral("无法启动程序。")
                        : m_runner.detail());
        return;
    }
    emit runStateChanged();
}

void AppController::handleRunFinished(int exitCode, QProcess::ExitStatus exitStatus,
                                      const QString &detail)
{
    ConsoleStyle style = ConsoleStyle::Success;
    if (m_runner.state() == ProcessRunner::Stopped)
        style = ConsoleStyle::Warning;
    else if (exitStatus == QProcess::CrashExit || exitCode != 0)
        style = ConsoleStyle::Error;

    ensureConsoleNewline();
    appendConsole(detail + QLatin1Char('\n'), style);
    setStatusMessage(detail);
    emit runStateChanged();
}

void AppController::sendInput(const QString &text)
{
    if (!m_runner.isRunning()) {
        setStatusMessage(QStringLiteral("程序未运行，无法发送输入。"));
        return;
    }
    if (!m_runner.sendInput(text))
        return;

    appendConsole(text.isEmpty() ? QStringLiteral("»\n")
                                 : QStringLiteral("» %1\n").arg(text),
                  ConsoleStyle::Input);
}

void AppController::continuePendingAction()
{
    const PendingIntent intent = m_pendingIntent;
    m_pendingIntent = PendingIntent::None;

    switch (intent) {
    case PendingIntent::New:
        m_document.replaceWithTemplate();
        resetForDocumentReplacement();
        setStatusMessage(QStringLiteral("已新建文档。"));
        break;
    case PendingIntent::Open:
        emit openFileDialogRequested();
        break;
    case PendingIntent::Close:
        emit closeApproved();
        break;
    case PendingIntent::None:
        break;
    }
}

void AppController::newDocument()
{
    if (m_runner.isRunning()) {
        setStatusMessage(QStringLiteral("请先停止正在运行的程序，再新建文档。"));
        return;
    }
    if (m_compileInProgress) {
        setStatusMessage(QStringLiteral("正在编译，请稍候再新建文档。"));
        return;
    }
    if (m_document.isModified()) {
        m_pendingIntent = PendingIntent::New;
        emit unsavedChangesRequested(QStringLiteral("新建文档"));
        return;
    }

    m_document.replaceWithTemplate();
    resetForDocumentReplacement();
    setStatusMessage(QStringLiteral("已新建文档。"));
}

void AppController::requestOpenDocument()
{
    if (m_runner.isRunning()) {
        setStatusMessage(QStringLiteral("请先停止正在运行的程序，再打开文件。"));
        return;
    }
    if (m_compileInProgress) {
        setStatusMessage(QStringLiteral("正在编译，请稍候再打开文件。"));
        return;
    }
    if (m_document.isModified()) {
        m_pendingIntent = PendingIntent::Open;
        emit unsavedChangesRequested(QStringLiteral("打开文件"));
        return;
    }
    emit openFileDialogRequested();
}

void AppController::openDocument(const QUrl &url)
{
    if (m_runner.isRunning()) {
        setStatusMessage(QStringLiteral("请先停止正在运行的程序，再打开文件。"));
        return;
    }
    if (m_compileInProgress) {
        setStatusMessage(QStringLiteral("正在编译，请稍候再打开文件。"));
        return;
    }

    const QString path = localPathFromUrl(url);
    if (path.isEmpty())
        return;

    QString error;
    if (!m_document.loadFromFile(path, &error)) {
        m_pendingIntent = PendingIntent::None;
        reportError(QStringLiteral("打开文件失败：%1").arg(error));
        return;
    }

    m_pendingIntent = PendingIntent::None;
    resetForDocumentReplacement();
    appendConsole(QStringLiteral("已打开文件：%1\n").arg(QDir::toNativeSeparators(path)),
                  ConsoleStyle::Info);
    setStatusMessage(QStringLiteral("已打开：%1").arg(QDir::toNativeSeparators(path)));
}

bool AppController::saveToPath(const QString &path)
{
    QString error;
    if (!m_document.saveToFile(path, &error)) {
        const QString message = QStringLiteral(
            "保存失败：%1\n文件：%2\n如果该位置需要管理员权限，请使用“另存为”保存到“文档\\KIDE”等可写目录。")
            .arg(error, QDir::toNativeSeparators(path));
        reportError(message);
        m_pendingIntent = PendingIntent::None;
        return false;
    }
    setStatusMessage(QStringLiteral("已保存：%1").arg(QDir::toNativeSeparators(path)));
    return true;
}

bool AppController::saveCurrentDocumentOrPrompt()
{
    if (!m_document.hasPath()) {
        emit saveFileDialogRequested();
        return false;
    }
    if (!isCurrentSaveTargetWritable()) {
        setStatusMessage(QStringLiteral(
            "当前文件所在位置不可写，请在“文档\\KIDE”等可写目录另存。"));
        appendConsole(QStringLiteral(
            "[提示] 当前文件所在目录或文件不可写，已打开“另存为”；请保存到可写目录。\n"),
            ConsoleStyle::Warning);
        emit saveFileDialogRequested();
        return false;
    }
    return saveToPath(m_document.filePath());
}

void AppController::saveDocument()
{
    saveCurrentDocumentOrPrompt();
}

void AppController::requestSaveDocumentAs()
{
    emit saveFileDialogRequested();
}

void AppController::saveDocumentAt(const QUrl &url)
{
    QString path = localPathFromUrl(url);
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().isEmpty())
        path += QStringLiteral(".cpp");

    if (!saveToPath(path))
        return;
    continuePendingAction();
}

void AppController::cancelPendingAction()
{
    if (m_pendingIntent != PendingIntent::None) {
        m_pendingIntent = PendingIntent::None;
        setStatusMessage(QStringLiteral("已取消操作。"));
    }
}

void AppController::resolveUnsavedChanges(int choice)
{
    switch (choice) {
    case 0: // save
        if (m_document.hasPath()) {
            if (saveCurrentDocumentOrPrompt())
                continuePendingAction();
        } else {
            emit saveFileDialogRequested();
        }
        break;
    case 1: // discard
        continuePendingAction();
        break;
    default: // cancel
        m_pendingIntent = PendingIntent::None;
        setStatusMessage(QStringLiteral("已取消操作。"));
        break;
    }
}

bool AppController::requestClose()
{
    if (m_document.isModified()) {
        m_pendingIntent = PendingIntent::Close;
        emit unsavedChangesRequested(QStringLiteral("退出程序"));
        return false;
    }
    return true;
}

void AppController::updateSource(const QString &text)
{
    m_document.updateFromEditor(text);
    updateBuildFresh();
}

QString AppController::currentSource() const
{
    return m_document.sourceText();
}

void AppController::requestCompilerConfiguration()
{
    emit compilerDialogRequested();
}

void AppController::setCompilerPath(const QUrl &url)
{
    const QString path = localPathFromUrl(url);
    QString error;
    if (!m_toolchain.setCompilerPath(path, &error)) {
        reportError(error);
        return;
    }
    m_compiler.setCompilerPath(m_toolchain.compilerPath());
    setStatusMessage(m_toolchain.isAvailable()
                         ? QStringLiteral("已配置编译器：%1").arg(m_toolchain.compilerPath())
                         : QStringLiteral("编译器不可用：%1").arg(m_toolchain.compilerPath()));
}

void AppController::shutdown()
{
    if (m_shuttingDown)
        return;
    m_shuttingDown = true;
    m_runAfterCompile = false;
    m_runner.shutdown(2000);
    m_compiler.shutdown(2000);
    m_sessionDir.reset();
}
