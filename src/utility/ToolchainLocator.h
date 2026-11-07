#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;

// Finds and validates the external MinGW-w64 g++ used to compile student code.
// Search order:
//   1. explicit configuration saved by the user (status bar dialog or QSettings)
//   2. KIDE_GPP environment variable (CONTESTIDE_GPP accepted for compatibility)
//   3. g++ shipped next to the application / next to the Qt installation
//   4. common MinGW-w64 locations
//   5. PATH
// Nothing outside this class hard-codes a compiler path.
class ToolchainLocator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString compilerPath READ compilerPath NOTIFY toolchainChanged)
    Q_PROPERTY(bool available READ isAvailable NOTIFY toolchainChanged)
    Q_PROPERTY(QString version READ version NOTIFY toolchainChanged)
    Q_PROPERTY(QString summary READ summary NOTIFY toolchainChanged)

public:
    explicit ToolchainLocator(QObject *parent = nullptr);
    ~ToolchainLocator() override;

    void refresh();

    // Returns false (and fills errorMessage) when the selected file is not a
    // runnable executable.  An empty path clears the saved configuration.
    bool setCompilerPath(const QString &path, QString *errorMessage);

    QString compilerPath() const { return m_compilerPath; }
    bool isAvailable() const { return m_available; }
    QString version() const { return m_version; }
    QString summary() const { return m_summary; }

    static QStringList candidatePaths();
    static QString settingsFilePath();

signals:
    void toolchainChanged();

private:
    void applyCandidate(const QString &path);
    void probeVersion(const QString &path);
    void cancelProbe();
    static QString findConfiguredPath();
    static QStringList mingwCandidatesFromRoot(const QString &root);

    QProcess *m_probe = nullptr;
    QString m_compilerPath;
    QString m_version;
    QString m_summary;
    bool m_available = false;
};
