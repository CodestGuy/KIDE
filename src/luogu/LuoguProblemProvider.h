#pragma once

#include "oj/ProblemData.h"

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>

class QNetworkReply;

// Fetches Luogu's current server-rendered problem page and parses the
// `lentille-context` JSON payload embedded in it.  No undocumented endpoint is
// assumed to be stable; if the page shape changes the provider fails explicitly.
class LuoguProblemProvider : public QObject
{
    Q_OBJECT

public:
    explicit LuoguProblemProvider(QObject *parent = nullptr);

    void fetch(const QString &problemId);
    bool isLoading() const { return m_loading; }

    // Exposed for deterministic parser tests.
    static bool parseProblemPage(const QByteArray &page, const QString &expectedProblemId,
                                 ProblemData *problem, QString *errorMessage);

signals:
    void loadingChanged(bool loading);
    void problemLoaded(const ProblemData &problem);
    void loadFailed(const QString &message);

private:
    void handleFinished();

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    QTimer m_timeout;
    QString m_requestedProblemId;
    bool m_loading = false;
};
