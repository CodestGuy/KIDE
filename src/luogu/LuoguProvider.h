#pragma once

#include "oj/OJProvider.h"

class LuoguProvider : public OJProvider
{
    Q_OBJECT

public:
    explicit LuoguProvider(QObject *parent = nullptr);

    QString id() const override { return QStringLiteral("luogu"); }
    QString displayName() const override { return QStringLiteral("洛谷"); }

    bool supportsProblemId(const QString &problemId) const override;
    void applyAuthState(AuthState state) { setAuthState(state); }
    QString normalizeProblemId(const QString &input, QString *errorMessage = nullptr) const override;
    QString problemUrl(const QString &problemId) const override;

    bool supportsRemoteSubmit() const override { return true; }
    QString remoteSubmitUnavailableReason() const override
    {
        return QStringLiteral("洛谷提交通过 IDE 内嵌的官方 WebView2 页面完成；"
                              "自动填写失败时可在同一页面人工提交。");
    }

private:
    static bool canonicalId(const QString &candidate, QString *normalized, QString *errorMessage);
};
