#pragma once

#include <QByteArray>
#include <QString>
#include <QStringConverter>
#include <QStringDecoder>

// Incremental text decoder for child-process output.
//
// UTF-8 is the primary encoding.  QStringDecoder keeps decoder state between
// calls, so a multi-byte character split across two read() boundaries is
// decoded correctly.  If a byte sequence is not valid UTF-8 (common when a
// Windows console program writes in the active code page), the decoder switches
// permanently to the system encoding for that stream.  That is a pragmatic
// first-stage fallback, not a general encoding detector.
class Utf8StreamDecoder
{
public:
    Utf8StreamDecoder();

    QString decode(const QByteArray &bytes);
    void reset();

    // True once decode() has fallen back to the system code page.
    bool usingSystemEncoding() const { return m_systemMode; }
    // True when the last decode() call triggered the fallback.
    bool switchedToSystemThisCall() const { return m_switchedThisCall; }

private:
    QStringDecoder m_utf8{QStringConverter::Utf8};
    QStringDecoder m_system{QStringConverter::System};
    bool m_systemMode = false;
    bool m_switchedThisCall = false;
};
