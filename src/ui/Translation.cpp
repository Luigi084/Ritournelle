// SPDX-License-Identifier: GPL-3.0-or-later
#include "Translation.h"

#include <QCoreApplication>
#include <QEvent>
#include <QLocale>
#include <QSettings>
#include <memory>

#include "core/Languages.h"
#include "core/TsTranslator.h"

namespace Translation {
namespace {
std::unique_ptr<rt::core::TsTranslator> g_translator;
QString g_current = QStringLiteral("en");
} // namespace

bool apply(const QString& code) {
    bool ok = true;
    std::unique_ptr<rt::core::TsTranslator> next;
    const QString res = rt::core::translationResource(code);
    if (!res.isEmpty()) {
        next = std::make_unique<rt::core::TsTranslator>();
        if (!next->loadTs(res)) {
            next.reset();
            ok = false;
        }
    }
    if (g_translator) QCoreApplication::removeTranslator(g_translator.get());
    g_translator = std::move(next);
    if (g_translator) QCoreApplication::installTranslator(g_translator.get());
    g_current = ok ? code : QStringLiteral("en");
    QLocale::setDefault(QLocale(g_current));
    // Without a translator, the change of language is announced all the same (back to English).
    if (!g_translator) {
        QEvent e(QEvent::LanguageChange);
        QCoreApplication::sendEvent(QCoreApplication::instance(), &e);
    }
    return ok;
}

QString current() { return g_current; }

QString setting() { return QSettings().value(QStringLiteral("ui/language")).toString(); }

void setSetting(const QString& code) { QSettings().setValue(QStringLiteral("ui/language"), code); }

} // namespace Translation
