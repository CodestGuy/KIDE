#include "utility/Utf8StreamDecoder.h"

Utf8StreamDecoder::Utf8StreamDecoder() = default;

QString Utf8StreamDecoder::decode(const QByteArray &bytes)
{
    m_switchedThisCall = false;
    if (bytes.isEmpty())
        return {};

    if (m_systemMode)
        return m_system(bytes);

    QString text = m_utf8(bytes);
    if (!m_utf8.hasError())
        return text;

    // The UTF-8 decoder has already emitted replacement characters for this
    // chunk.  Reset it and decode the same chunk again with the system codec,
    // then keep using the system codec for the rest of this stream.
    m_utf8.resetState();
    m_systemMode = true;
    m_switchedThisCall = true;
    return m_system(bytes);
}

void Utf8StreamDecoder::reset()
{
    m_utf8 = QStringDecoder(QStringConverter::Utf8);
    m_system = QStringDecoder(QStringConverter::System);
    m_systemMode = false;
    m_switchedThisCall = false;
}
