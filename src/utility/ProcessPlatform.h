#pragma once

#include <QString>

class QProcess;

// Platform tuning for child processes.  Keeping this in one place means the
// rest of the business code stays portable.
namespace ProcessPlatform {

// On Windows console programs started from a GUI process would otherwise pop
// up a console window.  CREATE_NO_WINDOW keeps the compiler and the student
// program hidden while their stdio pipes keep working.
void configureBackgroundProcess(QProcess *process);

// Prepends a directory to the child process' PATH.  This is required for a
// MinGW g++ installed outside PATH: cc1plus and the student executable need the
// MinGW runtime DLLs, and the IDE's own PATH does not necessarily contain them.
void prependToProcessPath(QProcess *process, const QString &directory);

// QProcess reports a normal exit for Windows processes that terminate with an
// NTSTATUS crash code (for example an access violation).  Such a code has the
// high bit set and therefore arrives as a negative int.  This helper lets the
// runner classify those as abnormal endings.  False on other platforms, where
// QProcess already reports signals through CrashExit.
bool isAbnormalExitCode(int exitCode);

} // namespace ProcessPlatform
