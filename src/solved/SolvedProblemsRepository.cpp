#include "solved/SolvedProblemsRepository.h"

#include <algorithm>

namespace {
bool isLuoguDifficulty(int value)
{
    return value >= 0 && value <= 8;
}
}

SolvedProblemsRepository::SolvedProblemsRepository(QObject *parent)
    : QObject(parent)
{
}

QString SolvedProblemsRepository::keyFor(const QString &ojCode, const QString &problemId)
{
    return ojCode.trimmed().toLower() + QLatin1Char('\n')
        + problemId.trimmed().toUpper();
}

bool SolvedProblemsRepository::isSolved(const QString &ojCode,
                                        const QString &problemId) const
{
    return m_items.contains(keyFor(ojCode, problemId));
}

int SolvedProblemsRepository::difficulty(const QString &ojCode,
                                         const QString &problemId) const
{
    const auto it = m_items.constFind(keyFor(ojCode, problemId));
    return it == m_items.constEnd() ? -1 : it->difficulty;
}

QDateTime SolvedProblemsRepository::acceptedAt(const QString &ojCode,
                                               const QString &problemId) const
{
    const auto it = m_items.constFind(keyFor(ojCode, problemId));
    return it == m_items.constEnd() ? QDateTime() : it->acceptedAt;
}

int SolvedProblemsRepository::countForOJ(const QString &ojCode) const
{
    const QString normalized = ojCode.trimmed().toLower();
    int result = 0;
    for (auto it = m_items.constBegin(); it != m_items.constEnd(); ++it) {
        if (it->ojCode.compare(normalized, Qt::CaseInsensitive) == 0)
            ++result;
    }
    return result;
}

QStringList SolvedProblemsRepository::problemIdsForOJ(const QString &ojCode) const
{
    const QString normalized = ojCode.trimmed().toLower();
    QStringList result;
    for (auto it = m_items.constBegin(); it != m_items.constEnd(); ++it) {
        if (it->ojCode.compare(normalized, Qt::CaseInsensitive) == 0)
            result.append(it->problemId);
    }
    result.sort();
    return result;
}

QVariantList SolvedProblemsRepository::all() const
{
    QList<SolvedProblemRecord> ordered = m_items.values();
    std::sort(ordered.begin(), ordered.end(),
              [](const SolvedProblemRecord &a, const SolvedProblemRecord &b) {
        if (a.acceptedAt == b.acceptedAt) {
            if (a.ojCode == b.ojCode)
                return a.problemId < b.problemId;
            return a.ojCode < b.ojCode;
        }
        return a.acceptedAt < b.acceptedAt;
    });
    QVariantList result;
    result.reserve(ordered.size());
    for (const SolvedProblemRecord &record : ordered) {
        QVariantMap item;
        item.insert(QStringLiteral("oj"), record.ojCode);
        item.insert(QStringLiteral("problem_id"), record.problemId);
        item.insert(QStringLiteral("difficulty"),
                    record.difficulty >= 0 ? QVariant(record.difficulty) : QVariant());
        item.insert(QStringLiteral("accepted_at"),
                    record.acceptedAt.toUTC().toString(Qt::ISODateWithMs));
        result.append(item);
    }
    return result;
}

QString SolvedProblemsRepository::difficultyLabel(const QString &ojCode, int value) const
{
    if (ojCode.trimmed().compare(QStringLiteral("luogu"), Qt::CaseInsensitive) != 0)
        return value >= 0 ? QStringLiteral("难度 %1").arg(value)
                          : QStringLiteral("未知");
    switch (value) {
    case 0: return QStringLiteral("暂无评定");
    case 1: return QStringLiteral("入门");
    case 2: return QStringLiteral("普及-");
    case 3: return QStringLiteral("普及");
    case 4: return QStringLiteral("普及+/提高-");
    case 5: return QStringLiteral("提高");
    case 6: return QStringLiteral("提高+/省选-");
    case 7: return QStringLiteral("省选/NOI-");
    case 8: return QStringLiteral("NOI/NOI+/CTS");
    default: return QStringLiteral("未知");
    }
}

QString SolvedProblemsRepository::difficultyColor(const QString &ojCode, int value) const
{
    if (ojCode.trimmed().compare(QStringLiteral("luogu"), Qt::CaseInsensitive) != 0)
        return QStringLiteral("#5A6473");
    if (!isLuoguDifficulty(value))
        return QStringLiteral("#5A6473");
    static const char *colors[] = {
        "#8C8C8C", "#E74C3C", "#F39C12", "#F1C40F",
        "#2ECC71", "#1ABC9C", "#3498DB", "#9B59B6", "#2C3E50"
    };
    return QString::fromLatin1(colors[value]);
}

void SolvedProblemsRepository::clear()
{
    const bool hadItems = !m_items.isEmpty();
    const bool wasSyncing = m_syncing;
    const bool wasReady = m_ready;
    const bool hadError = !m_lastError.isEmpty();
    m_items.clear();
    m_syncing = false;
    m_ready = false;
    m_lastError.clear();
    if (hadItems)
        emit changed();
    if (wasSyncing)
        emit syncingChanged();
    if (wasReady)
        emit readyChanged();
    if (hadError)
        emit lastErrorChanged();
}

void SolvedProblemsRepository::beginSync()
{
    if (!m_syncing) {
        m_syncing = true;
        emit syncingChanged();
    }
    if (m_ready) {
        m_ready = false;
        emit readyChanged();
    }
    if (!m_lastError.isEmpty()) {
        m_lastError.clear();
        emit lastErrorChanged();
    }
}

void SolvedProblemsRepository::finishSync()
{
    if (m_syncing) {
        m_syncing = false;
        emit syncingChanged();
    }
    if (!m_ready) {
        m_ready = true;
        emit readyChanged();
    }
}

void SolvedProblemsRepository::failSync(const QString &message)
{
    if (m_syncing) {
        m_syncing = false;
        emit syncingChanged();
    }
    if (m_lastError != message) {
        m_lastError = message;
        emit lastErrorChanged();
    }
}

void SolvedProblemsRepository::upsert(const SolvedProblemRecord &record)
{
    if (record.ojCode.isEmpty() || record.problemId.isEmpty())
        return;
    const QString key = keyFor(record.ojCode, record.problemId);
    auto it = m_items.find(key);
    if (it == m_items.end()) {
        SolvedProblemRecord normalized = record;
        normalized.ojCode = normalized.ojCode.trimmed().toLower();
        normalized.problemId = normalized.problemId.trimmed().toUpper();
        m_items.insert(key, normalized);
        emit changed();
        emit problemAdded(normalized.ojCode, normalized.problemId);
        return;
    }
    bool changedValue = false;
    if (it->difficulty < 0 && record.difficulty >= 0) {
        it->difficulty = record.difficulty;
        changedValue = true;
    }
    if ((!it->acceptedAt.isValid() && record.acceptedAt.isValid())
        || (record.acceptedAt.isValid() && record.acceptedAt < it->acceptedAt)) {
        it->acceptedAt = record.acceptedAt;
        changedValue = true;
    }
    if (changedValue)
        emit changed();
}
