#include "editor/LineNumberGutter.h"

#include <QAbstractTextDocumentLayout>
#include <QFontMetricsF>
#include <QPainter>
#include <QQuickTextDocument>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>

LineNumberGutter::LineNumberGutter(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
}

void LineNumberGutter::setTextDocument(QQuickTextDocument *document)
{
    if (m_textDocument == document)
        return;

    if (m_contentsConnection)
        QObject::disconnect(m_contentsConnection);
    if (m_destroyConnection)
        QObject::disconnect(m_destroyConnection);

    m_textDocument = document;
    if (document && document->textDocument()) {
        m_contentsConnection = QObject::connect(
            document->textDocument(), &QTextDocument::contentsChanged, this,
            [this] { update(); });
        m_destroyConnection = QObject::connect(document, &QObject::destroyed, this, [this] {
            m_textDocument = nullptr;
            update();
        });
    }

    update();
    emit textDocumentChanged();
}

void LineNumberGutter::setScrollY(qreal value)
{
    if (qFuzzyCompare(m_scrollY, value))
        return;
    m_scrollY = value;
    update();
    emit scrollYChanged();
}

void LineNumberGutter::setTopPadding(qreal value)
{
    if (qFuzzyCompare(m_topPadding, value))
        return;
    m_topPadding = value;
    update();
    emit topPaddingChanged();
}

void LineNumberGutter::setTextColor(const QColor &color)
{
    if (m_textColor == color)
        return;
    m_textColor = color;
    update();
    emit textColorChanged();
}

void LineNumberGutter::setCurrentLine(int line)
{
    if (m_currentLine == line)
        return;
    m_currentLine = line;
    update();
    emit currentLineChanged();
}

void LineNumberGutter::setCurrentLineColor(const QColor &color)
{
    if (m_currentLineColor == color)
        return;
    m_currentLineColor = color;
    update();
    emit currentLineColorChanged();
}

void LineNumberGutter::paint(QPainter *painter)
{
    if (!m_textDocument)
        return;

    QTextDocument *document = m_textDocument->textDocument();
    if (!document)
        return;

    QAbstractTextDocumentLayout *layout = document->documentLayout();
    if (!layout)
        return;

    QFont font = document->defaultFont();
    const QFontMetricsF metrics(font);
    painter->setFont(font);
    painter->setPen(m_textColor);

    const qreal offset = m_topPadding + document->documentMargin() - m_scrollY;
    const qreal right = width() - 10.0;

    for (QTextBlock block = document->begin(); block.isValid(); block = block.next()) {
        const QRectF blockRect = layout->blockBoundingRect(block);
        const qreal top = blockRect.top() + offset;
        if (top > height())
            break;
        if (top + blockRect.height() < 0.0)
            continue;

        const QString number = QString::number(block.blockNumber() + 1);
        qreal ascent = metrics.ascent();
        if (QTextLayout *blockLayout = block.layout()) {
            if (blockLayout->lineCount() > 0)
                ascent = blockLayout->lineAt(0).ascent();
        }
        const qreal baseline = top + ascent;
        const bool active = m_currentLineColor.isValid()
                            && block.blockNumber() + 1 == m_currentLine;
        painter->setPen(active ? m_currentLineColor : m_textColor);
        painter->drawText(QPointF(right - metrics.horizontalAdvance(number), baseline), number);
    }
}
