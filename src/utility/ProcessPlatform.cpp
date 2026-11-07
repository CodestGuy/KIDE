#include "utility/ProcessPlatform.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace ProcessPlatform {

void configureBackgroundProcess(QProcess *process)
{
    if (!process)
        return;

#ifdef Q_OS_WIN
    process->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments *arguments) {
            arguments->flags |= CREATE_NO_WINDOW;
        });
#else
    Q_UNUSED(process);
#endif
}

void prependToProcessPath(QProcess *process, const QString &directory)
{
    if (!process || directory.isEmpty())
        return;

    const QString absolute = QFileInfo(directory).absoluteFilePath();
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString existing = environment.value(QStringLiteral("PATH"));
    const QString separator(QDir::listSeparator());
    environment.insert(QStringLiteral("PATH"),
                       absolute + separator + existing);
    process->setProcessEnvironment(environment);
}

bool isAbnormalExitCode(int exitCode)
{
#ifdef Q_OS_WIN
    return exitCode < 0;
#else
    Q_UNUSED(exitCode);
    return false;
#endif
}

} // namespace ProcessPlatform
