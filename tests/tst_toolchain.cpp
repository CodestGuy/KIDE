#include "TestSupport.h"

#include "utility/ToolchainLocator.h"

#include <QStandardPaths>
#include <QtTest>

class ToolchainTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void setCompilerPathValidatesAndProbes();
    void rejectsInvalidExecutable();
    void discoversCompilerWithoutConfiguration();
    void projectLocalToolchainIsDiscovered();

private:
    QString m_compiler;
};

void ToolchainTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    m_compiler = findCompilerExecutable();
    if (m_compiler.isEmpty())
        QSKIP("No MinGW-w64 g++ found; skipping toolchain tests.");
}

void ToolchainTest::setCompilerPathValidatesAndProbes()
{
    ToolchainLocator locator;
    QString error;
    QVERIFY2(locator.setCompilerPath(m_compiler, &error), qPrintable(error));
    QCOMPARE(locator.compilerPath(), QFileInfo(m_compiler).canonicalFilePath());
    QTRY_VERIFY_WITH_TIMEOUT(locator.isAvailable(), 8000);
    QTRY_VERIFY_WITH_TIMEOUT(!locator.version().isEmpty(), 8000);
    QVERIFY(locator.summary().contains(QStringLiteral("g++")));
}

void ToolchainTest::rejectsInvalidExecutable()
{
    ToolchainLocator locator;
    QString error;
    QVERIFY(!locator.setCompilerPath(QStringLiteral("D:/definitely/not/here/g++.exe"), &error));
    QVERIFY(!error.isEmpty());
}

void ToolchainTest::discoversCompilerWithoutConfiguration()
{
    ToolchainLocator locator;
    QString error;
    QVERIFY2(locator.setCompilerPath(QString(), &error), qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(locator.isAvailable(), 8000);
    QVERIFY(QFileInfo(locator.compilerPath()).isExecutable());
    QTRY_VERIFY_WITH_TIMEOUT(!locator.version().isEmpty(), 8000);
}

void ToolchainTest::projectLocalToolchainIsDiscovered()
{
    const QDir appDir(QCoreApplication::applicationDirPath());
    const QString toolsRoot = QDir::cleanPath(appDir.filePath(QStringLiteral("../.qt/Tools")));
    if (!QDir(toolsRoot).exists())
        QSKIP("No project-local .qt/Tools directory relative to the test binary.");

    const QStringList candidates = ToolchainLocator::candidatePaths();
    bool found = false;
    for (const QString &candidate : candidates) {
        const QString cleaned = QDir::cleanPath(candidate);
        if (cleaned.startsWith(toolsRoot + QLatin1Char('/'), Qt::CaseInsensitive)
            && QFileInfo(cleaned).fileName().compare(QStringLiteral("g++.exe"),
                                                     Qt::CaseInsensitive) == 0) {
            found = true;
            break;
        }
    }
    QVERIFY2(found, "ancestor search did not include the project-local .qt/Tools compiler");
}

QTEST_GUILESS_MAIN(ToolchainTest)
#include "tst_toolchain.moc"
