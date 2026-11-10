#pragma once

#include <QList>
#include <QMetaType>
#include <QString>

struct SampleData
{
    QString input;
    QString expectedOutput;
};

struct ProblemData
{
    QString platformId;
    QString problemId;
    QString title;
    QString sourceUrl;

    // Markdown from Luogu's structured content.  Kept separate from samples so
    // the panel can switch renderers without touching the source.
    QString background;
    QString description;
    QString statementMarkdown;
    QString rawStatement;
    QString inputDescription;
    QString outputDescription;
    QString hint;

    int timeLimitMs = 0;
    int memoryLimitMB = 0;
    // -1 means the source did not provide a usable difficulty.  0 is a real
    // "unrated" value for Luogu and must not be confused with unknown.
    int difficulty = -1;
    QList<SampleData> samples;

    bool valid = false;
};

Q_DECLARE_METATYPE(ProblemData)
