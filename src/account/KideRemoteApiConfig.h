#pragma once

#include <QObject>
#include <QString>

// Configuration for the public KIDE account API.  Release builds always use
// the compiled official endpoint and the system trust store.  Development
// overrides are possible only with KIDE_ACCOUNT_API_ALLOW_OVERRIDE=1; legacy
// QSettings or tunnel values cannot redirect a released client.
class KideRemoteApiConfig : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString baseUrl READ baseUrl WRITE setBaseUrl NOTIFY baseUrlChanged)
    Q_PROPERTY(QString caFile READ caFile WRITE setCaFile NOTIFY caFileChanged)
    Q_PROPERTY(QString source READ source NOTIFY sourceChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY validityChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit KideRemoteApiConfig(QObject *parent = nullptr);

    QString baseUrl() const { return m_baseUrl; }
    QString caFile() const { return m_caFile; }
    QString source() const { return m_source; }
    bool valid() const { return m_valid; }
    QString lastError() const { return m_lastError; }

    void setBaseUrl(const QString &value);
    void setCaFile(const QString &value);
    Q_INVOKABLE void reload();

signals:
    void baseUrlChanged();
    void caFileChanged();
    void sourceChanged();
    void validityChanged();
    void lastErrorChanged();

private:
    void applyBaseUrl(const QString &value, const QString &source);
    void applyCaFile(const QString &value);
    void setLastError(const QString &error);
    void updateValidity();

    QString m_baseUrl;
    QString m_caFile;
    QString m_source = QStringLiteral("official");
    QString m_lastError;
    bool m_valid = false;
    bool m_environmentOverride = false;
};
