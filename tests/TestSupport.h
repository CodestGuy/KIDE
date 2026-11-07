#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QStandardPaths>
#include <QString>

// Finds the external MinGW g++ used by the test suite.  Tests skip themselves
// when no compiler is available instead of silently passing.
inline QString findCompilerExecutable()
{
    QString fromEnvironment = qEnvironmentVariable("KIDE_GPP");
    if (fromEnvironment.isEmpty())
        fromEnvironment = qEnvironmentVariable("CONTESTIDE_GPP");
    if (QFileInfo(fromEnvironment).isExecutable())
        return fromEnvironment;

    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("g++"));
    if (!onPath.isEmpty())
        return onPath;

    const QDir qtBin(QLibraryInfo::path(QLibraryInfo::BinariesPath));
    const QStringList roots = {
        qtBin.filePath(QStringLiteral("../..")),
        qtBin.filePath(QStringLiteral("../../..")),
        qtBin.filePath(QStringLiteral("../../../..")),
    };
    for (const QString &root : roots) {
        QDir directory(root);
        if (!directory.exists())
            continue;
        const QFileInfoList entries = directory.entryInfoList(
            {QStringLiteral("mingw*"), QStringLiteral("Tools")},
            QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo &entry : entries) {
            if (entry.fileName() == QStringLiteral("Tools")) {
                const QFileInfoList tools = QDir(entry.absoluteFilePath()).entryInfoList(
                    {QStringLiteral("mingw*")}, QDir::Dirs | QDir::NoDotAndDotDot);
                for (const QFileInfo &tool : tools) {
                    const QString candidate = tool.absoluteFilePath()
                        + QStringLiteral("/bin/g++.exe");
                    if (QFileInfo(candidate).isExecutable())
                        return candidate;
                }
            } else {
                const QString candidate = entry.absoluteFilePath()
                    + QStringLiteral("/bin/g++.exe");
                if (QFileInfo(candidate).isExecutable())
                    return candidate;
            }
        }
    }
    return {};
}

inline bool writeTextFile(const QString &path, const QByteArray &contents, QString *error = nullptr)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    if (file.write(contents) != contents.size()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}
