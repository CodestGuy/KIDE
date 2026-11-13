#include "ac/AcSettlement.h"

#include <QRegularExpression>
#include <QStringList>
#include <algorithm>
#include <cmath>

namespace {
QString normalized(const QString &value)
{
    return value.trimmed().toLower();
}

QString recordKey(const QString &oj, const QString &problemId,
                  const QString &recordId)
{
    return normalized(oj) + QLatin1Char('/') + normalized(problemId)
        + QLatin1Char('/') + recordId.trimmed();
}
}

AcSettlement::AcSettlement(QObject *parent)
    : QObject(parent)
{
}

void AcSettlement::beginPractice(const QString &oj, const QString &problemId,
                                 const QString &kideUser,
                                 const QString &ojUser)
{
    // A successful load is an explicit new practice activation, including a
    // deliberate reload of the same problem.
    m_sessionOj = oj.trimmed();
    m_sessionProblemId = problemId.trimmed();
    m_sessionKideUser = kideUser.trimmed();
    m_sessionOjUser = ojUser.trimmed();
    m_retryCount = 0;
    m_acceptedRecordId.clear();
    m_seenRecords.clear();
    m_sessionActive = !m_sessionProblemId.isEmpty();
    ++m_sessionGeneration;
    emit practiceChanged();
}

void AcSettlement::invalidatePractice()
{
    const bool wasActive = m_sessionActive;
    m_sessionOj.clear();
    m_sessionProblemId.clear();
    m_sessionKideUser.clear();
    m_sessionOjUser.clear();
    m_retryCount = 0;
    m_acceptedRecordId.clear();
    m_seenRecords.clear();
    m_sessionActive = false;
    if (wasActive)
        emit practiceChanged();
}

void AcSettlement::noteAccountIdentity(const QString &kideUser,
                                       const QString &ojUser)
{
    if (!m_sessionActive)
        return;
    if (kideUser.trimmed() != m_sessionKideUser
            || ojUser.trimmed() != m_sessionOjUser) {
        invalidatePractice();
    }
}

bool AcSettlement::sessionMatches(const QString &oj, const QString &problemId,
                                  const QString &kideUser,
                                  const QString &ojUser) const
{
    if (!m_sessionActive)
        return false;
    if (normalized(oj) != normalized(m_sessionOj))
        return false;
    if (normalized(problemId) != normalized(m_sessionProblemId))
        return false;
    if (kideUser.trimmed() != m_sessionKideUser)
        return false;
    return ojUser.trimmed() == m_sessionOjUser;
}

void AcSettlement::noteTerminalSubmission(const QString &oj,
                                          const QString &problemId,
                                          const QString &recordId,
                                          const QString &status,
                                          bool actualSubmission,
                                          const QString &kideUser,
                                          const QString &ojUser)
{
    if (!actualSubmission || recordId.trimmed().isEmpty())
        return;
    if (!sessionMatches(oj, problemId, kideUser, ojUser))
        return;
    if (!isTerminalStatus(status))
        return;
    const QString key = recordKey(oj, problemId, recordId);
    if (m_seenRecords.contains(key))
        return;
    m_seenRecords.insert(key);
    if (isFailureStatus(status)) {
        ++m_retryCount;
        emit practiceChanged();
    } else if (normalized(status) == QStringLiteral("accepted")) {
        m_acceptedRecordId = recordId.trimmed();
    }
}

bool AcSettlement::beginReward(const QString &oj, const QString &problemId,
                               const QString &recordId,
                               const QString &timeText,
                               const QString &memoryText,
                               const QString &codeLengthText)
{
    if (recordId.trimmed().isEmpty())
        return false;
    if (m_rewardActive)
        return false;
    if (!m_acceptedRecordId.isEmpty()
            && recordId.trimmed() != m_acceptedRecordId) {
        return false;
    }
    m_rewardActive = true;
    m_rewardOj = oj.trimmed();
    m_rewardProblemId = problemId.trimmed();
    m_rewardRecordId = recordId.trimmed();
    // Freeze the value now; a later problem load must not change this reward.
    m_rewardRetryCount = m_sessionActive ? m_retryCount : 0;
    m_time = parseTimeMs(timeText);
    m_memoryKb = parseMemoryKb(memoryText);
    m_codeBytes = parseCodeBytes(codeLengthText);
    emit dataChanged();
    return true;
}

void AcSettlement::updateRecordDetails(const QString &recordId,
                                       const QString &timeText,
                                       const QString &memoryText,
                                       const QString &codeLengthText)
{
    if (!m_rewardActive || recordId.trimmed() != m_rewardRecordId)
        return;
    bool changed = false;
    if (const auto value = parseTimeMs(timeText); value && value != m_time) {
        m_time = value;
        changed = true;
    }
    if (const auto value = parseMemoryKb(memoryText); value && value != m_memoryKb) {
        m_memoryKb = value;
        changed = true;
    }
    if (const auto value = parseCodeBytes(codeLengthText);
        value && value != m_codeBytes) {
        m_codeBytes = value;
        changed = true;
    }
    if (changed)
        emit dataChanged();
}

void AcSettlement::clearReward()
{
    if (!m_rewardActive)
        return;
    m_rewardActive = false;
    m_rewardOj.clear();
    m_rewardProblemId.clear();
    m_rewardRecordId.clear();
    m_time.reset();
    m_memoryKb.reset();
    m_codeBytes.reset();
    m_rewardRetryCount = 0;
    emit dataChanged();
}

void AcSettlement::beginDemo()
{
    m_rewardActive = true;
    m_rewardOj = QStringLiteral("luogu");
    m_rewardProblemId = QStringLiteral("P1001");
    m_rewardRecordId = QStringLiteral("demo");
    m_rewardRetryCount = 1;
    m_time = 40;
    m_memoryKb = 856;
    m_codeBytes = 113;
    emit dataChanged();
}

QVariantMap AcSettlement::parseRecordMetrics(const QString &text) const
{
    QVariantMap result;
    const QString body = text;
    const auto first = [&body](const QRegularExpression &re) {
        const auto match = re.match(body);
        return match.hasMatch() ? match.captured(1).trimmed() : QString();
    };

    // Prefer the summary labels.  The record page also contains per-test
    // numbers; an unlabelled fallback is only used when the summary label is
    // absent, and never in a way that adds individual test points together.
    QString time = first(QRegularExpression(
        QStringLiteral("(?:用时|时间|Time)\\s*[:：]?\\s*([0-9]+(?:\\.[0-9]+)?\\s*(?:ms|s))"),
        QRegularExpression::CaseInsensitiveOption));
    if (time.isEmpty())
        time = first(QRegularExpression(QStringLiteral("([0-9]+\\s*ms)"),
                                        QRegularExpression::CaseInsensitiveOption));

    QString memory = first(QRegularExpression(
        QStringLiteral("(?:内存|空间|Memory)\\s*[:：]?\\s*([0-9.]+\\s*(?:KB|MB|GB))"),
        QRegularExpression::CaseInsensitiveOption));
    if (memory.isEmpty())
        memory = first(QRegularExpression(
            QStringLiteral("([0-9.]+\\s*(?:KB|MB|GB))"),
            QRegularExpression::CaseInsensitiveOption));

    QString codeLength = first(QRegularExpression(
        QStringLiteral("(?:代码长度|码长|Code Length)\\s*[:：]?\\s*([0-9.]+\\s*[KMG]?B)"),
        QRegularExpression::CaseInsensitiveOption));

    if (!time.isEmpty())
        result.insert(QStringLiteral("time"), time);
    if (!memory.isEmpty())
        result.insert(QStringLiteral("memory"), memory);
    if (!codeLength.isEmpty())
        result.insert(QStringLiteral("codeLength"), codeLength);
    return result;
}

bool AcSettlement::isTerminalStatus(const QString &status)
{
    const QString value = normalized(status);
    if (value.isEmpty())
        return false;
    static const QStringList intermediate = {
        QStringLiteral("waiting"), QStringLiteral("judging"),
        QStringLiteral("pending"), QStringLiteral("compiling"),
        QStringLiteral("running"), QStringLiteral("queuing"),
        QStringLiteral("queueing"), QStringLiteral("testing")
    };
    return !intermediate.contains(value);
}

bool AcSettlement::isFailureStatus(const QString &status)
{
    const QString value = normalized(status);
    static const QSet<QString> failures = {
        QStringLiteral("wrong answer"),
        QStringLiteral("time limit exceeded"),
        QStringLiteral("memory limit exceeded"),
        QStringLiteral("runtime error"),
        QStringLiteral("compile error"),
        QStringLiteral("output limit exceeded"),
        QStringLiteral("partially accepted"),
        QStringLiteral("unaccepted")
    };
    return failures.contains(value);
}

std::optional<qint64> AcSettlement::parseTimeMs(const QString &text)
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*([0-9]+(?:\\.[0-9]+)?)\\s*(ms|s)?\\s*$"),
        QRegularExpression::CaseInsensitiveOption);
    const auto match = re.match(text);
    if (!match.hasMatch())
        return std::nullopt;
    bool ok = false;
    const double value = match.captured(1).toDouble(&ok);
    if (!ok || value < 0.0)
        return std::nullopt;
    const QString unit = match.captured(2).toLower();
    return static_cast<qint64>(std::llround(value * (unit == QStringLiteral("s") ? 1000.0 : 1.0)));
}

std::optional<qint64> AcSettlement::parseMemoryKb(const QString &text)
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*([0-9]+(?:\\.[0-9]+)?)\\s*(B|KB|MB|GB)\\s*$"),
        QRegularExpression::CaseInsensitiveOption);
    const auto match = re.match(text);
    if (!match.hasMatch())
        return std::nullopt;
    bool ok = false;
    const double value = match.captured(1).toDouble(&ok);
    if (!ok || value < 0.0)
        return std::nullopt;
    const QString unit = match.captured(2).toUpper();
    double kb = value;
    if (unit == QStringLiteral("B"))
        kb = value / 1024.0;
    else if (unit == QStringLiteral("MB"))
        kb = value * 1024.0;
    else if (unit == QStringLiteral("GB"))
        kb = value * 1024.0 * 1024.0;
    return static_cast<qint64>(std::llround(kb));
}

std::optional<qint64> AcSettlement::parseCodeBytes(const QString &text)
{
    static const QRegularExpression re(
        QStringLiteral("^\\s*([0-9]+(?:\\.[0-9]+)?)\\s*(B|KB|MB|GB)?\\s*$"),
        QRegularExpression::CaseInsensitiveOption);
    const auto match = re.match(text);
    if (!match.hasMatch())
        return std::nullopt;
    bool ok = false;
    const double value = match.captured(1).toDouble(&ok);
    if (!ok || value < 0.0)
        return std::nullopt;
    const QString unit = match.captured(2).isEmpty()
        ? QStringLiteral("B") : match.captured(2).toUpper();
    double bytes = value;
    if (unit == QStringLiteral("KB"))
        bytes = value * 1024.0;
    else if (unit == QStringLiteral("MB"))
        bytes = value * 1024.0 * 1024.0;
    else if (unit == QStringLiteral("GB"))
        bytes = value * 1024.0 * 1024.0 * 1024.0;
    return static_cast<qint64>(std::llround(bytes));
}
