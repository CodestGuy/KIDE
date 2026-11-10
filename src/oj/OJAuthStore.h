#pragma once

#include "oj/OJProvider.h"

#include <QHash>
#include <QString>

// Per-platform authentication records.  OJManager owns this store and only
// projects the record for the selected platform into QML.  The request token is
// deliberately stored with the platform, so a late async callback cannot be
// applied to a different platform or to a newer request on the same platform.
class OJAuthStore
{
public:
    using AuthState = OJProvider::AuthState;

    struct Record
    {
        AuthState state = AuthState::Unknown;
        QString user;
        QString externalUid;
        quint64 requestToken = 0;
    };

    AuthState stateFor(const QString &platformId) const
    {
        return m_records.value(platformId).state;
    }

    QString userFor(const QString &platformId) const
    {
        return m_records.value(platformId).user;
    }

    QString externalUidFor(const QString &platformId) const
    {
        return m_records.value(platformId).externalUid;
    }

    void setExternalUid(const QString &platformId, const QString &uid)
    {
        m_records[platformId].externalUid = uid.trimmed();
    }

    void setState(const QString &platformId, AuthState state,
                  const QString &user = {})
    {
        auto &record = m_records[platformId];
        record.state = state;
        if (!user.isEmpty())
            record.user = user;
    }

    void clearUser(const QString &platformId)
    {
        m_records[platformId].user.clear();
        m_records[platformId].externalUid.clear();
    }

    quint64 beginRequest(const QString &platformId)
    {
        auto &record = m_records[platformId];
        return ++record.requestToken;
    }

    bool isRequestCurrent(const QString &platformId, quint64 requestToken) const
    {
        const auto it = m_records.constFind(platformId);
        return it != m_records.constEnd() && it->requestToken == requestToken;
    }

    void invalidateRequests(const QString &platformId)
    {
        ++m_records[platformId].requestToken;
    }

private:
    QHash<QString, Record> m_records;
};
