// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>

// The language of the user interface, changed while the application runs: every window receives a
// QEvent::LanguageChange and writes its texts again.
namespace Translation {

// Installs the translation of this language ("en": none). False when its file could not be read.
bool apply(const QString& code);
// The language in use ("en", "fr"...).
QString current();
// Saved choice: "" = the system's language.
QString setting();
void setSetting(const QString& code);

} // namespace Translation
