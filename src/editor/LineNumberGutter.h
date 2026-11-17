#pragma once

#include <QColor>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QQuickTextDocument>

class QTextDocument;

// Line-number gutter painted from the editor's real QTextDocument layout.
//
// Using blockBoundingRect() means the numbers follow the exact line heights of
// the document (including lines with CJK fallback fonts), and no text is
// copied just to render the gutter.  QML drives scrollY from its Flickable.
class LineNumberGutter : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QQuickTextDocument *textDocument READ textDocument WRITE setTextDocument
                   NOTIFY textDocumentChanged)
    Q_PROPERTY(qreal scrollY READ scrollY WRITE setScrollY NOTIFY scrollYChanged)
    Q_PROPERTY(qreal topPadding READ topPadding WRITE setTopPadding NOTIFY topPaddingChanged)
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY textColorChanged)
    // Optional: 1-based line whose number is drawn in currentLineColor.
    Q_PROPERTY(int currentLine READ currentLine WRITE setCurrentLine NOTIFY currentLineChanged)
    Q_PROPERTY(QColor currentLineColor READ currentLineColor WRITE setCurrentLineColor
                   NOTIFY currentLineColorChanged)

public:
    explicit LineNumberGutter(QQuickItem *parent = nullptr);

    void paint(QPainter *painter) override;

    QQuickTextDocument *textDocument() const { return m_textDocument; }
    void setTextDocument(QQuickTextDocument *document);

    qreal scrollY() const { return m_scrollY; }
    void setScrollY(qreal value);

    qreal topPadding() const { return m_topPadding; }
    void setTopPadding(qreal value);

    QColor textColor() const { return m_textColor; }
    void setTextColor(const QColor &color);

    int currentLine() const { return m_currentLine; }
    void setCurrentLine(int line);

    QColor currentLineColor() const { return m_currentLineColor; }
    void setCurrentLineColor(const QColor &color);

signals:
    void textDocumentChanged();
    void scrollYChanged();
    void topPaddingChanged();
    void textColorChanged();
    void currentLineChanged();
    void currentLineColorChanged();

private:
    QPointer<QQuickTextDocument> m_textDocument;
    QMetaObject::Connection m_contentsConnection;
    QMetaObject::Connection m_destroyConnection;
    qreal m_scrollY = 0.0;
    qreal m_topPadding = 0.0;
    QColor m_textColor{QStringLiteral("#667085")};
    int m_currentLine = 0;
    QColor m_currentLineColor;
};
