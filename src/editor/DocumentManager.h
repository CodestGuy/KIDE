#pragma once

#include <QObject>
#include <QString>

// Owns the single C++ document currently edited by the IDE.
//
// Text ownership rule: QML owns the live text while the user types; every
// keystroke is pushed to updateFromEditor().  Whole-document replacements
// (new/open) travel the other way through contentReplaced(); QML must only
// assign that text when the signal fires, never as part of a binding.  This
// keeps cursor, selection and undo history from being reset while typing.
class DocumentManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString filePath READ filePath NOTIFY filePathChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY filePathChanged)
    Q_PROPERTY(bool modified READ isModified NOTIFY modifiedChanged)
    Q_PROPERTY(QString sourceText READ sourceText NOTIFY sourceTextChanged)
    Q_PROPERTY(quint64 revision READ revision NOTIFY revisionChanged)

public:
    enum class LineEnding { Lf, CrLf };

    explicit DocumentManager(QObject *parent = nullptr);

    static QString defaultTemplate();

    bool loadFromFile(const QString &path, QString *errorMessage);
    bool saveToFile(const QString &path, QString *errorMessage);

    void replaceWithTemplate();
    void replaceContent(const QString &text, const QString &path, bool modified);
    void updateFromEditor(const QString &text);

    QString filePath() const { return m_filePath; }
    QString fileName() const;
    bool hasPath() const { return !m_filePath.isEmpty(); }
    bool isModified() const { return m_modified; }
    QString sourceText() const { return m_text; }
    quint64 revision() const { return m_revision; }
    LineEnding lineEnding() const { return m_lineEnding; }
    bool hasUtf8Bom() const { return m_utf8Bom; }

signals:
    void contentReplaced(const QString &text);
    void sourceTextChanged();
    void filePathChanged();
    void modifiedChanged();
    void revisionChanged();

private:
    void setModified(bool modified);

    QString m_text;
    QString m_filePath;
    bool m_modified = false;
    quint64 m_revision = 0;
    LineEnding m_lineEnding = LineEnding::Lf;
    bool m_utf8Bom = false;
};
