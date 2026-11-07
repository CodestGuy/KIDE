#pragma once

#include "oj/ProblemData.h"

#include <QString>

namespace ProblemRenderer {

// Builds the sandboxed HTML document loaded into the dedicated problem
// WebView2 profile. The template lives under assets/web/problem.html.
QString render(const ProblemData &problem, const QString &templatePath, QString *error = nullptr);

// Directory that WebView2Item maps to the local asset virtual host.
QString assetsDirectory();

} // namespace ProblemRenderer
