#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVector>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

// One item from the "已通过的题目" section of a Luogu practice page.
struct LuoguPracticeItem
{
    QString problemId;
    int difficulty = -1;
};

struct LuoguPracticeData
{
    QString uid;
    QVector<LuoguPracticeItem> items;
    QHash<int, int> countsByDifficulty;
    int reportedCount = -1;
    int total = 0;
};

// Reads one explicitly requested public Luogu practice page with a normal
// background HTTP request.  It never creates a window or a WebView2 control.
class LuoguPracticeReader : public QObject
{
    Q_OBJECT

public:
    explicit LuoguPracticeReader(QObject *parent = nullptr);

    void fetch(const QString &uid, const QString &cookieHeader = {});
    void cancel();

    // Exposed for unit tests.  Only the lentille-context payload generated for
    // the "user.show" practice template is accepted; links elsewhere on the
    // page are deliberately ignored.
    static bool parsePracticeHtml(const QByteArray &html, const QString &expectedUid,
                                  LuoguPracticeData *data, QString *error,
                                  bool *privacyBlocked = nullptr);

signals:
    void progressText(const QString &text);
    void finished(const LuoguPracticeData &data);
    void privacyBlocked(const QString &message);
    void failed(const QString &message);

private:
    void startRequest(const QUrl &url, bool allowRedirectRetry = true);
    void handleReply(QNetworkReply *reply);
    void scheduleRetry(const QString &error);
    void fail(const QString &message);
    void clearReply();

    QNetworkAccessManager *m_network = nullptr;
    QTimer *m_timeout = nullptr;
    QNetworkReply *m_reply = nullptr;
    QString m_uid;
    QString m_cookieHeader;
    int m_attempt = 0;
    int m_redirects = 0;
    bool m_active = false;
    bool m_timedOut = false;
};
