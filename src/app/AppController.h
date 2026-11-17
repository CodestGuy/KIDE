#pragma once

#include "compiler/CompilerManager.h"
#include "editor/DocumentManager.h"
#include "runner/ProcessRunner.h"
#include "utility/ToolchainLocator.h"

#include <QObject>
#include <QPointer>
#include <QQuickTextDocument>
#include <QString>
#include <QUrl>

#include <memory>

class CppHighlighter;
class QTemporaryDir;
class QTextDocument;

// Coordination layer between QML and the business modules.  QML talks to this
// one object; it never creates processes or touches files itself.
class AppController : public QObject
{
    Q_OBJECT

    // The current document text.  Notified only by contentReplaced(): QML
    // reads it once at startup and on whole-document replacement, never as a
    // two-way binding.  Keystrokes flow the other way through updateSource().
    Q_PROPERTY(QString sourceText READ sourceText NOTIFY contentReplaced)
    Q_PROPERTY(QString currentFilePath READ currentFilePath NOTIFY documentChanged)
    Q_PROPERTY(QString documentFileName READ documentFileName NOTIFY documentChanged)
    Q_PROPERTY(bool documentModified READ documentModified NOTIFY documentChanged)
    Q_PROPERTY(QString cppStandard READ cppStandard CONSTANT)
    Q_PROPERTY(QString monoFontFamily READ monoFontFamily CONSTANT)

    Q_PROPERTY(bool compiling READ isCompiling NOTIFY compileStateChanged)
    Q_PROPERTY(bool compileSucceeded READ compileSucceeded NOTIFY compileStateChanged)
    Q_PROPERTY(bool compileFailed READ compileFailed NOTIFY compileStateChanged)
    Q_PROPERTY(QString compileStatusText READ compileStatusText NOTIFY compileStateChanged)
    Q_PROPERTY(QString compileStateKey READ compileStateKey NOTIFY compileStateChanged)
    Q_PROPERTY(bool buildFresh READ buildFresh NOTIFY buildFreshChanged)

    // First parsed compiler-error location, for the abyss editor marker.
    // hasCompileError is false whenever there is no parseable error line, so
    // the UI never points at a fabricated location.
    Q_PROPERTY(bool hasCompileError READ hasCompileError NOTIFY compileErrorChanged)
    Q_PROPERTY(int errorLine READ errorLine NOTIFY compileErrorChanged)
    Q_PROPERTY(int errorColumn READ errorColumn NOTIFY compileErrorChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY compileErrorChanged)
    // A compile failure is dismissed when the user closes the error callout or
    // the error tentacle.  This suppresses the callout for linker failures that
    // have no source location without restoring the old status bar.
    Q_PROPERTY(bool compileFailureDismissed READ compileFailureDismissed
                   NOTIFY compileFailureDismissedChanged)
    // Incremented on every successful compile; QML watches it to play the
    // one-shot bioluminescent edge glow without reacting to stale state.
    Q_PROPERTY(int compileSuccessPulse READ compileSuccessPulse NOTIFY compileSuccessPulseChanged)

    Q_PROPERTY(bool running READ isRunning NOTIFY runStateChanged)
    Q_PROPERTY(QString runStatusText READ runStatusText NOTIFY runStateChanged)
    Q_PROPERTY(QString runStateKey READ runStateKey NOTIFY runStateChanged)
    Q_PROPERTY(QString runDetail READ runDetail NOTIFY runStateChanged)
    Q_PROPERTY(QString runWorkingDirectory READ runWorkingDirectory NOTIFY runStateChanged)
    Q_PROPERTY(int runExitCode READ runExitCode NOTIFY runStateChanged)

    Q_PROPERTY(QUrl saveDialogFolder READ saveDialogFolder NOTIFY saveDialogDefaultsChanged)
    Q_PROPERTY(QUrl saveDialogFile READ saveDialogFile NOTIFY saveDialogDefaultsChanged)
    Q_PROPERTY(QUrl openDialogFolder READ openDialogFolder NOTIFY saveDialogDefaultsChanged)
    Q_PROPERTY(int editorFontSize READ editorFontSize WRITE setEditorFontSize
                   NOTIFY editorFontSizeChanged)

    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString compilerPath READ compilerPath NOTIFY toolchainChanged)
    Q_PROPERTY(bool compilerAvailable READ compilerAvailable NOTIFY toolchainChanged)
    Q_PROPERTY(QString compilerStatusText READ compilerStatusText NOTIFY toolchainChanged)
    Q_PROPERTY(QString compilerSummary READ compilerSummary NOTIFY toolchainChanged)

    Q_PROPERTY(QString consoleText READ consoleText NOTIFY consoleTextChanged)
    Q_PROPERTY(bool consoleTruncated READ consoleTruncated NOTIFY consoleTruncatedChanged)

public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    // ---- document -------------------------------------------------------
    Q_INVOKABLE void newDocument();
    Q_INVOKABLE void requestOpenDocument();
    Q_INVOKABLE void openDocument(const QUrl &url);
    Q_INVOKABLE void saveDocument();
    Q_INVOKABLE void requestSaveDocumentAs();
    Q_INVOKABLE void saveDocumentAt(const QUrl &url);
    Q_INVOKABLE void updateSource(const QString &text);
    // Current live document text.  sourceText's NOTIFY is intentionally limited
    // to whole-document replacement, so editor-adjacent features must read this
    // explicit accessor instead of binding to the stale property.
    Q_INVOKABLE QString currentSource() const;
    Q_INVOKABLE void cancelPendingAction();
    Q_INVOKABLE void resolveUnsavedChanges(int choice);
    Q_INVOKABLE bool requestClose();

    // ---- compile / run --------------------------------------------------
    Q_INVOKABLE void compile();
    Q_INVOKABLE void run();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void sendInput(const QString &text);

    // ---- QML integration ------------------------------------------------
    Q_INVOKABLE void attachEditor(QQuickTextDocument *document);
    Q_INVOKABLE void attachConsole(QQuickTextDocument *document);
    Q_INVOKABLE void clearConsole();
    Q_INVOKABLE void requestCompilerConfiguration();
    Q_INVOKABLE void setCompilerPath(const QUrl &url);
    void setEditorFontSize(int size);

    void shutdown();

    // ---- property accessors --------------------------------------------
    QString sourceText() const { return m_document.sourceText(); }
    QString currentFilePath() const { return m_document.filePath(); }
    QString documentFileName() const { return m_document.fileName(); }
    bool documentModified() const { return m_document.isModified(); }
    QString cppStandard() const;
    QString monoFontFamily() const { return m_monoFontFamily; }
    int editorFontSize() const { return m_editorFontSize; }

    bool isCompiling() const { return m_compileInProgress; }
    bool compileSucceeded() const { return m_compileSucceeded; }
    bool compileFailed() const { return m_compileFailed; }
    QString compileStatusText() const;
    QString compileStateKey() const;
    bool buildFresh() const { return m_buildFresh; }

    bool hasCompileError() const { return m_hasCompileError; }
    int errorLine() const { return m_errorLine; }
    int errorColumn() const { return m_errorColumn; }
    QString errorMessage() const { return m_errorMessage; }
    bool compileFailureDismissed() const { return m_compileFailureDismissed; }
    int compileSuccessPulse() const { return m_compileSuccessPulse; }

    // Dismisses the current compile-error marker (e.g. when the user clicks the
    // tentacle or the editor is reset).  Does not touch the compile state.
    Q_INVOKABLE void dismissCompileError();

    // Visual-test only: force the error marker without a real compile, so the
    // abyss tentacle can be screenshotted.  Never used by the normal flow.
    Q_INVOKABLE void demoCompileError(int line, int column, const QString &message);

    // Visual-test only: fire the compile-success edge glow without a compile.
    Q_INVOKABLE void demoSuccessPulse();

    bool isRunning() const { return m_consoleProcess
        && m_consoleProcess->state() != QProcess::NotRunning; }
    QString runStatusText() const;
    QString runStateKey() const;
    QString runDetail() const;
    QString runWorkingDirectory() const { return m_runWorkingDirectory; }
    int runExitCode() const;

    QUrl saveDialogFolder() const;
    QUrl saveDialogFile() const;
    QUrl openDialogFolder() const;

    QString statusMessage() const { return m_statusMessage; }
    QString compilerPath() const { return m_toolchain.compilerPath(); }
    bool compilerAvailable() const { return m_toolchain.isAvailable(); }
    QString compilerStatusText() const;
    QString compilerSummary() const { return m_toolchain.summary(); }

    QString consoleText() const { return m_consoleText; }
    bool consoleTruncated() const { return m_consoleTruncated; }

signals:
    void documentChanged();
    void contentReplaced(const QString &text);
    void unsavedChangesRequested(const QString &actionLabel);
    void openFileDialogRequested();
    void saveFileDialogRequested();
    void closeApproved();
    void compilerDialogRequested();

    void compileStateChanged();
    void buildFreshChanged();
    void compileErrorChanged();
    void compileFailureDismissedChanged();
    void compileSuccessPulseChanged();
    void runStateChanged();
    void statusMessageChanged();
    void saveDialogDefaultsChanged();
    void editorFontSizeChanged();
    void toolchainChanged();
    void consoleTextChanged();
    void consoleTruncatedChanged();
    void consoleAppended();
    void consoleCleared();
    void notificationRequested(const QString &message, bool isError);

private:
    enum class PendingIntent { None, New, Open, Close };
    enum class ConsoleStyle { Output, Info, Error, Success, Warning, Input, Section };

    void startCompile(bool autoRun);
    void handleCompileFinished(bool success, quint64 revision, const QString &executablePath,
                               const QString &summary, int elapsedMs);
    void launchProgram();
    void handleRunFinished(int exitCode, QProcess::ExitStatus exitStatus, const QString &detail);
    void terminateNativeConsole();

    void continuePendingAction();
    bool saveCurrentDocumentOrPrompt();
    bool isCurrentSaveTargetWritable() const;
    bool isDirectoryWritable(const QString &directory) const;
    QString defaultSaveDirectory() const;
    bool saveToPath(const QString &path);
    void resetForDocumentReplacement();
    void updateBuildFresh();

    bool ensureSession();
    void pruneBuildOutputs();
    QString snapshotBaseName() const;
    void handleMissingCompiler();
    void failCompile(const QString &message);

    void setStatusMessage(const QString &message);
    void reportError(const QString &message);

    void appendConsole(const QString &text, ConsoleStyle style);
    void ensureConsoleNewline();
    void appendCompilerOutput(const QString &text);
    void trimConsoleFor(int incomingCharacters);
    void trimConsoleDocumentToKeep();
    void markConsoleTruncated();
    void renderConsoleText(const QString &text, ConsoleStyle style);
    QTextDocument *consoleDocument() const;

    DocumentManager m_document;
    ToolchainLocator m_toolchain;
    CompilerManager m_compiler;
    ProcessRunner m_runner;
    QProcess *m_consoleProcess = nullptr;

    QPointer<QQuickTextDocument> m_editorDocument;
    QPointer<QQuickTextDocument> m_consoleDocument;
    QPointer<CppHighlighter> m_highlighter;

    std::unique_ptr<QTemporaryDir> m_sessionDir;
    QString m_buildDir;
    QString m_workDir;
    QString m_snapshotDir;

    QString m_executablePath;
    quint64 m_buildRevision = 0;
    bool m_buildSuccess = false;
    bool m_buildFresh = false;
    bool m_runAfterCompile = false;

    bool m_compileInProgress = false;
    bool m_compileSucceeded = false;
    bool m_compileFailed = false;
    bool m_compileCanceled = false;
    int m_compileElapsedMs = 0;
    int m_compileSerial = 0;
    QString m_compileDisplayName;

    // Abyss compile-error marker state, parsed from the accumulated diagnostics.
    QString m_compileOutputBuffer;
    QString m_compileSourceName;
    QString m_compileSourceText;
    bool m_hasCompileError = false;
    int m_errorLine = 0;
    int m_errorColumn = 0;
    QString m_errorMessage;
    bool m_compileFailureDismissed = true;
    int m_compileSuccessPulse = 0;

    void setCompileError(bool hasError, int line, int column, const QString &message);
    void setCompileFailureDismissed(bool dismissed);

    QString m_statusMessage;
    QString m_runWorkingDirectory;
    QString m_consoleText;
    bool m_consoleTruncated = false;

    PendingIntent m_pendingIntent = PendingIntent::None;
    QString m_monoFontFamily;
    int m_editorFontSize = 15;
    bool m_shuttingDown = false;
};
