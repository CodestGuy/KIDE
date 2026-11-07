#include "utility/ToolchainLocator.h"

#include "utility/ProcessPlatform.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

namespace {
constexpr int kProbeTimeoutMs = 5000;
constexpr auto kSettingsGroup = "toolchain";

QString executableName()
{
#ifdef Q_OS_WIN
    return QStringLiteral("g++.exe");
#else
    return QStringLiteral("g++");
#endif
}
}

ToolchainLocator::ToolchainLocator(QObject *parent)
    : QObject(parent)
{
    refresh();
}

ToolchainLocator::~ToolchainLocator()
{
    cancelProbe();
}

QString ToolchainLocator::settingsFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return QDir(dir).filePath(QStringLiteral("settings.ini"));
}

QString ToolchainLocator::findConfiguredPath()
{
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    settings.beginGroup(QString::fromLatin1(kSettingsGroup));
    return settings.value(QStringLiteral("gppPath")).toString();
}

QStringList ToolchainLocator::mingwCandidatesFromRoot(const QString &root)
{
    QStringList result;
    QDir directory(root);
    if (!directory.exists())
        return result;

    const QStringList entries = directory.entryList(
        {QStringLiteral("mingw*"), QStringLiteral("MinGW*")}, QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        result << directory.filePath(entry + QStringLiteral("/bin/") + executableName());
        result << directory.filePath(entry + QStringLiteral("/mingw64/bin/") + executableName());
    }
    return result;
}

QStringList ToolchainLocator::candidatePaths()
{
    QStringList candidates;
    const auto add = [&candidates](const QString &path) {
        if (path.isEmpty())
            return;
        const QFileInfo info(path);
        const QString normalized = QDir::cleanPath(info.absoluteFilePath());
        if (!candidates.contains(normalized, Qt::CaseInsensitive))
            candidates.append(normalized);
    };

    QString envPath = qEnvironmentVariable("KIDE_GPP");
    if (envPath.isEmpty())
        envPath = qEnvironmentVariable("CONTESTIDE_GPP"); // legacy compatibility
    if (!envPath.isEmpty())
        add(envPath);

    const QDir appDir(QCoreApplication::applicationDirPath());
    add(appDir.filePath(executableName()));
    add(appDir.filePath(QStringLiteral("toolchain/bin/") + executableName()));
    add(appDir.filePath(QStringLiteral("compiler/bin/") + executableName()));
    add(appDir.filePath(QStringLiteral("../mingw64/bin/") + executableName()));
    add(appDir.filePath(QStringLiteral("../toolchain/bin/") + executableName()));

    // The application may live in a build/ or dist/ directory while the
    // project-local Qt/MinGW toolchain sits a few levels above it.  Walking up
    // from the executable lets the deployed IDE use the toolchain that was
    // installed for this project without any manual configuration.  This is the
    // normal case for KIDE.exe deployed beside and D:\KIDE\.qt\Tools\...
    QDir ancestor(appDir);
    for (int level = 0; level < 6; ++level) {
        add(ancestor.filePath(QStringLiteral("toolchain/bin/") + executableName()));
        add(ancestor.filePath(QStringLiteral("compiler/bin/") + executableName()));
        add(ancestor.filePath(QStringLiteral("mingw64/bin/") + executableName()));
        add(ancestor.filePath(QStringLiteral("mingw32/bin/") + executableName()));
        add(ancestor.filePath(executableName()));

        const QStringList toolRoots = {
            ancestor.filePath(QStringLiteral("Tools")),
            ancestor.filePath(QStringLiteral(".qt/Tools")),
            ancestor.filePath(QStringLiteral("Qt/Tools")),
        };
        for (const QString &root : toolRoots) {
            const QStringList found = mingwCandidatesFromRoot(root);
            for (const QString &path : found)
                add(path);
        }
        // Also handle an unpacked toolchain directory next to the app, e.g.
        // <project>/mingw64/bin/g++.exe or <project>/mingw1310_64/bin/g++.exe.
        const QStringList localMingw = mingwCandidatesFromRoot(ancestor.absolutePath());
        for (const QString &path : localMingw)
            add(path);

        if (!ancestor.cdUp())
            break;
    }

    // Qt installations on Windows commonly place MinGW under <Qt>/Tools or
    // directly beside the kit.  Derive these from the running Qt, never from a
    // hard-coded developer path.
    const QString qtBin = QLibraryInfo::path(QLibraryInfo::BinariesPath);
    const QDir qtBinDir(qtBin);
    const QStringList qtRoots = {
        qtBinDir.filePath(QStringLiteral("..")),
        qtBinDir.filePath(QStringLiteral("../Tools")),
        qtBinDir.filePath(QStringLiteral("../../Tools")),
        qtBinDir.filePath(QStringLiteral("../../../Tools")),
    };
    for (const QString &root : qtRoots) {
        const QStringList found = mingwCandidatesFromRoot(root);
        for (const QString &path : found)
            add(path);
    }

    const QString programFiles = qEnvironmentVariable("ProgramFiles");
    const QString programFilesX86 = qEnvironmentVariable("ProgramFiles(x86)");
    const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
    const QString systemDrive = qEnvironmentVariable("SystemDrive", QStringLiteral("C:"));

    const QStringList conventional = {
        programFiles + QStringLiteral("/mingw64/bin/") + executableName(),
        programFilesX86 + QStringLiteral("/mingw64/bin/") + executableName(),
        localAppData + QStringLiteral("/Programs/mingw64/bin/") + executableName(),
        systemDrive + QStringLiteral("/msys64/mingw64/bin/") + executableName(),
        systemDrive + QStringLiteral("/msys64/ucrt64/bin/") + executableName(),
        systemDrive + QStringLiteral("/msys64/clang64/bin/") + executableName(),
        programFiles + QStringLiteral("/CodeBlocks/MinGW/bin/") + executableName(),
        systemDrive + QStringLiteral("/MinGW/bin/") + executableName(),
    };
    for (const QString &path : conventional)
        add(path);

    // Typical Qt installations outside the project.
    const QString userProfile = qEnvironmentVariable("USERPROFILE");
    const QStringList qtToolRoots = {
        QStringLiteral("C:/Qt/Tools"),
        programFiles + QStringLiteral("/Qt/Tools"),
        userProfile + QStringLiteral("/Qt/Tools"),
    };
    for (const QString &root : qtToolRoots) {
        const QStringList found = mingwCandidatesFromRoot(root);
        for (const QString &path : found)
            add(path);
    }

    for (const QString &root : qtRoots) {
        const QStringList found = mingwCandidatesFromRoot(QDir(root).filePath(QStringLiteral("..")));
        for (const QString &path : found)
            add(path);
    }

    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("g++"));
    if (!onPath.isEmpty())
        add(onPath);

    return candidates;
}

void ToolchainLocator::refresh()
{
    cancelProbe();

    const QString configured = findConfiguredPath();
    if (!configured.isEmpty() && QFileInfo(configured).isExecutable()) {
        applyCandidate(QFileInfo(configured).absoluteFilePath());
        return;
    }

    for (const QString &candidate : candidatePaths()) {
        if (QFileInfo(candidate).isExecutable()) {
            applyCandidate(candidate);
            return;
        }
    }

    m_compilerPath.clear();
    m_version.clear();
    m_available = false;
    m_summary = QStringLiteral(
        "未找到 g++.exe。请安装 MinGW-w64、将其 bin 目录加入 PATH，或点击状态栏中的编译器状态手动选择。");
    emit toolchainChanged();
}

void ToolchainLocator::applyCandidate(const QString &path)
{
    m_compilerPath = path;
    m_version.clear();
    m_available = QFileInfo(path).isExecutable();
    if (!m_available) {
        m_summary = QStringLiteral("编译器不可用：%1").arg(path);
        emit toolchainChanged();
        return;
    }

    m_summary = QStringLiteral("正在检测 %1 …").arg(QFileInfo(path).fileName());
    emit toolchainChanged();
    probeVersion(path);
}

void ToolchainLocator::cancelProbe()
{
    if (!m_probe)
        return;
    m_probe->disconnect(this);
    if (m_probe->state() != QProcess::NotRunning) {
        m_probe->kill();
        m_probe->waitForFinished(1000);
    }
    m_probe->deleteLater();
    m_probe = nullptr;
}

void ToolchainLocator::probeVersion(const QString &path)
{
    auto *process = new QProcess(this);
    m_probe = process;
    process->setProcessChannelMode(QProcess::MergedChannels);
    ProcessPlatform::configureBackgroundProcess(process);

    QTimer::singleShot(kProbeTimeoutMs, process, [this, process, path] {
        if (m_probe != process)
            return;
        if (process->state() != QProcess::NotRunning)
            process->kill();
    });

    connect(process, &QProcess::errorOccurred, this, [this, process, path](QProcess::ProcessError error) {
        if (m_probe != process || error != QProcess::FailedToStart)
            return;
        m_probe = nullptr;
        process->deleteLater();
        if (m_compilerPath != path)
            return;
        m_available = false;
        m_version.clear();
        m_summary = QStringLiteral("无法运行编译器：%1").arg(process->errorString());
        emit toolchainChanged();
    });

    connect(process, &QProcess::finished, this,
            [this, process, path](int exitCode, QProcess::ExitStatus status) {
                if (m_probe != process)
                    return;
                m_probe = nullptr;
                const QString output = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
                process->deleteLater();

                if (m_compilerPath != path)
                    return;

                if (exitCode != 0 || status != QProcess::NormalExit) {
                    m_available = false;
                    m_version.clear();
                    m_summary = QStringLiteral("编译器无法正常运行：%1").arg(path);
                    emit toolchainChanged();
                    return;
                }

                const QRegularExpression versionPattern(QStringLiteral("(\\d+\\.\\d+(?:\\.\\d+)?)"));
                const auto match = versionPattern.match(output);
                m_version = match.hasMatch() ? match.captured(1) : QString();
                m_available = true;
                m_summary = m_version.isEmpty()
                    ? QStringLiteral("g++ 已就绪")
                    : QStringLiteral("g++ %1").arg(m_version);
                emit toolchainChanged();
            });

    process->start(path, {QStringLiteral("--version")});
}

bool ToolchainLocator::setCompilerPath(const QString &path, QString *errorMessage)
{
    if (path.trimmed().isEmpty()) {
        QSettings settings(settingsFilePath(), QSettings::IniFormat);
        settings.beginGroup(QString::fromLatin1(kSettingsGroup));
        settings.remove(QStringLiteral("gppPath"));
        settings.endGroup();
        refresh();
        return true;
    }

    const QFileInfo info(path);
    if (!info.exists()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("所选文件不存在：%1").arg(path);
        return false;
    }
    if (!info.isExecutable()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("所选文件不是可执行程序：%1").arg(path);
        return false;
    }

    QString absolute = info.canonicalFilePath();
    if (absolute.isEmpty())
        absolute = info.absoluteFilePath();

    QDir().mkpath(QFileInfo(settingsFilePath()).absolutePath());
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    settings.beginGroup(QString::fromLatin1(kSettingsGroup));
    settings.setValue(QStringLiteral("gppPath"), absolute);
    settings.endGroup();
    settings.sync();

    if (settings.status() != QSettings::NoError) {
        if (errorMessage)
            *errorMessage = QStringLiteral("无法保存编译器配置：%1").arg(settingsFilePath());
        return false;
    }

    cancelProbe();
    applyCandidate(absolute);
    return true;
}
