#pragma once

#include "oj/ProblemData.h"

#include <QByteArray>
#include <QJsonArray>
#include <QList>

// Converts Luogu's structured `samples` array into the platform-neutral model.
// Luogu currently returns arrays of [input, output] strings; malformed or
// partial entries are skipped instead of being guessed.
namespace SampleExtractor {

QList<SampleData> fromJson(const QJsonArray &samples, QString *warning = nullptr);

// A conservative fallback for already-structured HTML sample blocks.  It only
// accepts a <pre> immediately following a "sample input/output" heading, so
// ordinary code blocks in the statement are not mistaken for test data.
QList<SampleData> fromHtml(const QString &html, QString *warning = nullptr);

QString normalizeNewlines(const QString &text);

} // namespace SampleExtractor
