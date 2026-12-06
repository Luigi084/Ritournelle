// SPDX-License-Identifier: GPL-3.0-or-later
#include "Dialogs.h"

#include <QMessageBox>
#include <QPushButton>

namespace {
void show(QWidget* parent, QMessageBox::Icon icon, const QString& title, const QString& text, const QString& ok) {
    QMessageBox box(icon, title, text, QMessageBox::NoButton, parent);
    box.setTextFormat(Qt::PlainText);
    QPushButton* b = box.addButton(ok, QMessageBox::AcceptRole);
    box.setDefaultButton(b);
    box.setEscapeButton(b);
    box.exec();
}
} // namespace

void Dialogs::information(QWidget* parent, const QString& title, const QString& text) {
    show(parent, QMessageBox::Information, title, text, tr("OK"));
}

void Dialogs::warning(QWidget* parent, const QString& title, const QString& text) {
    show(parent, QMessageBox::Warning, title, text, tr("OK"));
}

bool Dialogs::confirm(QWidget* parent, const QString& title, const QString& text, const QString& yes) {
    QMessageBox box(QMessageBox::Question, title, text, QMessageBox::NoButton, parent);
    box.setTextFormat(Qt::PlainText);
    QPushButton* y = box.addButton(yes, QMessageBox::AcceptRole);
    QPushButton* n = box.addButton(tr("Cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(n);
    box.setEscapeButton(n);
    box.exec();
    return box.clickedButton() == y;
}
