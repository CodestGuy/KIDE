#include "editor/DocumentManager.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStringConverter>
#include <QStringDecoder>

namespace {
constexpr auto kUtf8BomBytes = "\xEF\xBB\xBF";
}

DocumentManager::DocumentManager(QObject *parent)
    : QObject(parent)
{
    m_text = defaultTemplate();
}

QString DocumentManager::defaultTemplate()
{
    return QStringLiteral(
        "#include <bits/stdc++.h>\n"
        "using namespace std;\n"
        "\n"
        "int main() {\n"
        "    \n"
        "    return 0;\n"
        "}\n");
}

QString DocumentManager::fileName() const
{
    if (m_filePath.isEmpty())
        return QStringLiteral("未命名.cpp");
    const QString name = QFileInfo(m_filePath).fileName();
    return name.isEmpty() ? QStringLiteral("未命名.cpp") : name;
}

bool DocumentManager::loadFromFile(const QString &path, QString *errorMessage)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorMessage)
            *errorMessage = QStringLiteral("无法打开文件：%1").arg(file.errorString());
        return false;
    }

    QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        if (errorMessage)
            *errorMessage = QStringLiteral("读取文件失败：%1").arg(file.errorString());
        return false;
    }

    const bool hasBom = bytes.startsWith(QByteArray(kUtf8BomBytes));
    if (hasBom)
        bytes.remove(0, 3);

    QStringDecoder utf8Decoder(QStringConverter::Utf8);
    QString text = utf8Decoder(bytes);
    if (utf8Decoder.hasError()) {
        // Keep legacy local-code-page sources readable.  Files are always
        // written back as UTF-8; see README for the encoding note.
        text = QString::fromLocal8Bit(bytes);
    }

    bool crlf = text.contains(QStringLiteral("\r\n"));
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));

    m_lineEnding = crlf ? LineEnding::CrLf : LineEnding::Lf;
    m_utf8Bom = hasBom;
    m_filePath = QFileInfo(path).absoluteFilePath();
    m_modified = false;
    ++m_revision;
    m_text = text;

    emit contentReplaced(m_text);
    emit filePathChanged();
    emit sourceTextChanged();
    emit modifiedChanged();
    emit revisionChanged();
    return true;
}

bool DocumentManager::saveToFile(const QString &path, QString *errorMessage)
{
    QByteArray bytes = m_text.toUtf8();
    if (m_lineEnding == LineEnding::CrLf)
        bytes.replace("\n", "\r\n");
    if (m_utf8Bom)
        bytes.prepend(QByteArray(kUtf8BomBytes));

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (errorMessage)
            *errorMessage = QStringLiteral("无法写入文件：%1").arg(file.errorString());
        return false;
    }

    const qint64 written = file.write(bytes);
    if (written != bytes.size()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("写入文件失败：%1").arg(file.errorString());
        file.cancelWriting();
        return false;
    }

    if (!file.commit()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("保存文件失败：%1").arg(file.errorString());
        return false;
    }

    const bool pathChanged = m_filePath != QFileInfo(path).absoluteFilePath();
    m_filePath = QFileInfo(path).absoluteFilePath();
    setModified(false);
    if (pathChanged)
        emit filePathChanged();
    return true;
}

void DocumentManager::replaceWithTemplate()
{
    m_lineEnding = LineEnding::Lf;
    m_utf8Bom = false;
    m_filePath.clear();
    m_modified = false;
    ++m_revision;
    m_text = defaultTemplate();

    emit contentReplaced(m_text);
    emit filePathChanged();
    emit sourceTextChanged();
    emit modifiedChanged();
    emit revisionChanged();
}

void DocumentManager::replaceContent(const QString &text, const QString &path, bool modified)
{
    m_text = text;
    m_filePath = path;
    m_modified = modified;
    ++m_revision;

    emit contentReplaced(m_text);
    emit filePathChanged();
    emit sourceTextChanged();
    emit modifiedChanged();
    emit revisionChanged();
}

void DocumentManager::updateFromEditor(const QString &text)
{
    if (text == m_text)
        return;

    m_text = text;
    ++m_revision;

    // Modified changes only once per edit session; do not emit a document
    // notification for every character typed.
    if (!m_modified)
        setModified(true);

    emit sourceTextChanged();
    emit revisionChanged();
}

void DocumentManager::setModified(bool modified)
{
    if (m_modified == modified)
        return;
    m_modified = modified;
    emit modifiedChanged();
}
