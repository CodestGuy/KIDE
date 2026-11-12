#include "oj/SubmissionVerdictModel.h"

#include <QDebug>
#include <QRegularExpression>

namespace {
constexpr int kResetDelayMs = 2500;

struct Verdict {
    QString label;
    QString background;
    QString foreground;
    QString state;
};

QString normalized(const QString &value)
{
    QString result = value.trimmed().toLower();
    result.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return result;
}

Verdict knownVerdict(const QString &status)
{
    const QString value = normalized(status);
    if (value == QStringLiteral("accepted") || value == QStringLiteral("通过"))
        return {QStringLiteral("AC"), QStringLiteral("#52C41A"),
                QStringLiteral("#0B1F09"), QStringLiteral("accepted")};
    if (value == QStringLiteral("wrong answer") || value == QStringLiteral("答案错误"))
        return {QStringLiteral("WA"), QStringLiteral("#E74C3C"),
                QStringLiteral("#FFFFFF"), QStringLiteral("wrongAnswer")};
    if (value == QStringLiteral("unaccepted") || value == QStringLiteral("未通过"))
        return {QStringLiteral("未通过"), QStringLiteral("#E74C3C"),
                QStringLiteral("#FFFFFF"), QStringLiteral("unaccepted")};
    if (value == QStringLiteral("partially accepted")
        || value == QStringLiteral("部分通过")) {
        return {QStringLiteral("部分"), QStringLiteral("#F39C12"),
                QStringLiteral("#15181E"), QStringLiteral("partiallyAccepted")};
    }
    if (value == QStringLiteral("runtime error") || value == QStringLiteral("运行错误"))
        return {QStringLiteral("RE"), QStringLiteral("#9D3DCF"),
                QStringLiteral("#FFFFFF"), QStringLiteral("runtimeError")};
    if (value == QStringLiteral("compile error") || value == QStringLiteral("编译错误"))
        return {QStringLiteral("CE"), QStringLiteral("#FADB14"),
                QStringLiteral("#15181E"), QStringLiteral("compileError")};
    if (value == QStringLiteral("time limit exceeded") || value == QStringLiteral("超时"))
        return {QStringLiteral("TLE"), QStringLiteral("#052242"),
                QStringLiteral("#F2F6FF"), QStringLiteral("timeLimitExceeded")};
    if (value == QStringLiteral("memory limit exceeded")
        || value == QStringLiteral("内存超限")) {
        return {QStringLiteral("MLE"), QStringLiteral("#052242"),
                QStringLiteral("#F2F6FF"), QStringLiteral("memoryLimitExceeded")};
    }
    if (value == QStringLiteral("output limit exceeded")
        || value == QStringLiteral("输出超限")) {
        return {QStringLiteral("OLE"), QStringLiteral("#052242"),
                QStringLiteral("#F2F6FF"), QStringLiteral("outputLimitExceeded")};
    }
    if (value == QStringLiteral("system error") || value == QStringLiteral("系统错误"))
        return {QStringLiteral("SE"), QStringLiteral("#6B4C9A"),
                QStringLiteral("#FFFFFF"), QStringLiteral("systemError")};
    if (value == QStringLiteral("skipped") || value == QStringLiteral("跳过"))
        return {QStringLiteral("跳过"), QStringLiteral("#5A6473"),
                QStringLiteral("#FFFFFF"), QStringLiteral("skipped")};
    if (value == QStringLiteral("unknown") || value == QStringLiteral("未知"))
        return {QStringLiteral("未知"), QStringLiteral("#5A6473"),
                QStringLiteral("#FFFFFF"), QStringLiteral("unknown")};
    if (!value.isEmpty())
        qWarning().noquote() << "submission verdict: unknown terminal status" << value;
    return {QStringLiteral("UKE"), QStringLiteral("#0E1D69"),
            QStringLiteral("#F2F6FF"), QStringLiteral("unknownError")};
}
}

SubmissionVerdictModel::SubmissionVerdictModel(QObject *parent)
    : QObject(parent)
{
    m_resetTimer.setSingleShot(true);
    connect(&m_resetTimer, &QTimer::timeout, this, [this] {
        if (m_state == State::Verdict)
            reset();
    });
    m_beginTimer.setSingleShot(true);
    m_beginTimer.setInterval(4000);
    connect(&m_beginTimer, &QTimer::timeout, this, [this] {
        if (m_state == State::Submitting)
            reset();
    });
    setResetDelayMs(kResetDelayMs);
}

void SubmissionVerdictModel::setResetDelayMs(int delayMs)
{
    m_resetTimer.setInterval(qMax(1, delayMs));
}

bool SubmissionVerdictModel::begin(const QString &problemId,
                                   const QString &platformId)
{
    const QString problem = problemId.trimmed();
    if (problem.isEmpty() || !m_clickEnabled)
        return false;
    ++m_generation;
    m_resetTimer.stop();
    m_beginTimer.start();
    m_problemId = problem;
    m_platformId = platformId.trimmed();
    setSubmitting();
    return true;
}

void SubmissionVerdictModel::observe(const QString &phase,
                                     const QString &status,
                                     const QString &message,
                                     const QString &submissionProblem,
                                     const QString &currentProblem,
                                     const QString &currentPlatform,
                                     bool autoActive)
{
    const QString current = currentProblem.trimmed();
    const QString platform = currentPlatform.trimmed();
    const QString submitted = submissionProblem.trimmed();

    if (!m_problemId.isEmpty()
        && (current != m_problemId || platform != m_platformId)) {
        reset();
        return;
    }

    if (m_problemId.isEmpty()) {
        // A submission started by the keyboard shortcut bypasses begin().
        // Adopt it only while it is still an active submission; a late
        // Finished event must not revive a button after a problem switch.
        if (current.isEmpty() || !activePhase(phase)
            || (!submitted.isEmpty() && submitted != current)) {
            return;
        }
        m_problemId = current;
        m_platformId = platform;
        ++m_generation;
        setSubmitting();
    }

    if (!submitted.isEmpty() && submitted != m_problemId)
        return;

    if (!autoActive && phase != QStringLiteral("Finished")
        && !errorPhase(phase) && phase != QStringLiteral("PreviewReady")) {
        if (m_state == State::Submitting || m_state == State::Judging)
            reset();
        return;
    }

    if (phase == QStringLiteral("Finished")) {
        m_beginTimer.stop();
        if (status.trimmed().isEmpty()) {
            // An empty final status is not an Unknown Error.  Keep the inline
            // control in the waiting state instead of inventing a verdict.
            setJudging();
            return;
        }
        if (ongoingStatus(status)) {
            setJudging();
            return;
        }
        const Verdict verdict = knownVerdict(status);
        if (verdict.state == QStringLiteral("accepted"))
            showAccepted();
        else
            showVerdict(verdict.label, verdict.background, verdict.foreground);
        return;
    }

    if (phase == QStringLiteral("WaitingForJudge")
        || phase == QStringLiteral("Judging")) {
        m_beginTimer.stop();
        setJudging();
        return;
    }

    if (errorPhase(phase)) {
        m_beginTimer.stop();
        if (!message.trimmed().isEmpty()) {
            qWarning().noquote() << "submission verdict error:" << phase << message;
            emit errorReported(message);
        }
        // Keep the failure on the submit button.  The QML toast is not used
        // for submission state anymore; a transient page-load failure must
        // not compete with the inline verdict.
        showError(phase);
        return;
    }

    if (phase == QStringLiteral("PreviewReady")
        || phase == QStringLiteral("Idle")) {
        if (m_state != State::Accepted && m_state != State::Verdict)
            reset();
        else if (phase == QStringLiteral("Idle") && !autoActive
                 && m_state == State::Accepted)
            return;
        return;
    }

    if (activePhase(phase)) {
        m_beginTimer.stop();
        setSubmitting();
    }
}

void SubmissionVerdictModel::reset()
{
    resetInternal();
}

void SubmissionVerdictModel::resetInternal()
{
    ++m_generation;
    m_resetTimer.stop();
    m_beginTimer.stop();
    m_problemId.clear();
    m_platformId.clear();
    m_state = State::Idle;
    applyOutputs(QStringLiteral("递交"), QStringLiteral("transparent"),
                 QStringLiteral("transparent"), QStringLiteral("idle"), true, false);
}

void SubmissionVerdictModel::setSubmitting()
{
    m_state = State::Submitting;
    applyOutputs(QStringLiteral("提交中"), QStringLiteral("#232A35"),
                 QStringLiteral("#E6EAF0"), QStringLiteral("submitting"), false, true);
}

void SubmissionVerdictModel::setJudging()
{
    m_state = State::Judging;
    applyOutputs(QStringLiteral("Judging"), QStringLiteral("#14558F"),
                 QStringLiteral("#F2F6FF"), QStringLiteral("judging"), false, true);
}

void SubmissionVerdictModel::showAccepted()
{
    m_resetTimer.stop();
    m_state = State::Accepted;
    applyOutputs(QStringLiteral("AC"), QStringLiteral("#52C41A"),
                 QStringLiteral("#0B1F09"), QStringLiteral("accepted"), true, false);
}

void SubmissionVerdictModel::showVerdict(const QString &label,
                                         const QString &background,
                                         const QString &foreground)
{
    m_state = State::Verdict;
    applyOutputs(label, background, foreground, QStringLiteral("verdict"), true, false);
    m_resetTimer.start();
}

void SubmissionVerdictModel::showError(const QString &phase)
{
    QString label = QStringLiteral("失败");
    QString background = QStringLiteral("#E74C3C");
    QString foreground = QStringLiteral("#FFFFFF");
    if (phase == QStringLiteral("ManualRequired")) {
        label = QStringLiteral("手动");
    } else if (phase == QStringLiteral("Cancelled")) {
        label = QStringLiteral("取消");
        background = QStringLiteral("#5A6473");
    } else if (phase == QStringLiteral("NeedLogin")) {
        label = QStringLiteral("登录");
        background = QStringLiteral("#14558F");
    } else if (phase == QStringLiteral("VerificationRequired")
               || phase == QStringLiteral("CaptchaExtractionFailed")) {
        label = QStringLiteral("验证");
        background = QStringLiteral("#F39C12");
        foreground = QStringLiteral("#15181E");
    } else if (phase == QStringLiteral("SubmissionUnconfirmed")) {
        label = QStringLiteral("待确认");
        background = QStringLiteral("#F39C12");
        foreground = QStringLiteral("#15181E");
    }
    m_state = State::Verdict;
    applyOutputs(label, background, foreground, QStringLiteral("verdict"),
                 true, false);
    m_resetTimer.start();
}

void SubmissionVerdictModel::applyOutputs(const QString &label,
                                          const QString &background,
                                          const QString &foreground,
                                          const QString &state,
                                          bool clickEnabled,
                                          bool busy)
{
    const bool outputsChanged = m_label != label || m_background != background
        || m_foreground != foreground || m_stateName != state
        || m_clickEnabled != clickEnabled || m_busy != busy;
    m_label = label;
    m_background = background;
    m_foreground = foreground;
    m_stateName = state;
    m_clickEnabled = clickEnabled;
    m_busy = busy;
    if (outputsChanged)
        emit changed();
}

bool SubmissionVerdictModel::activePhase(const QString &phase)
{
    static const QStringList phases = {
        QStringLiteral("CheckingSession"),
        QStringLiteral("OpeningOfficialPage"),
        QStringLiteral("WaitingForEditor"),
        QStringLiteral("FillingCode"),
        QStringLiteral("VerifyingSubmission"),
        QStringLiteral("TriggeringSubmit"),
        QStringLiteral("AwaitingConfirmation"),
        QStringLiteral("CaptchaRequired"),
        QStringLiteral("CaptchaDisplayed"),
        QStringLiteral("CaptchaLoading"),
        QStringLiteral("CaptchaReady"),
        QStringLiteral("CaptchaVerifying"),
        QStringLiteral("CaptchaRejected"),
        QStringLiteral("WaitingForJudge"),
        QStringLiteral("Judging")
    };
    return phases.contains(phase);
}

bool SubmissionVerdictModel::errorPhase(const QString &phase)
{
    static const QStringList phases = {
        QStringLiteral("Failed"),
        QStringLiteral("ManualRequired"),
        QStringLiteral("Cancelled"),
        QStringLiteral("NeedLogin"),
        QStringLiteral("VerificationRequired"),
        QStringLiteral("CaptchaExtractionFailed"),
        QStringLiteral("SubmissionUnconfirmed")
    };
    return phases.contains(phase);
}

bool SubmissionVerdictModel::ongoingStatus(const QString &status)
{
    const QString value = normalized(status);
    static const QStringList ongoing = {
        QStringLiteral("waiting"),
        QStringLiteral("judging"),
        QStringLiteral("pending"),
        QStringLiteral("compiling"),
        QStringLiteral("running"),
        QStringLiteral("queuing"),
        QStringLiteral("queueing"),
        QStringLiteral("testing"),
        QStringLiteral("等待评测"),
        QStringLiteral("评测中"),
        QStringLiteral("正在评测")
    };
    return ongoing.contains(value);
}
