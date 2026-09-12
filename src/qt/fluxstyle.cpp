// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/fluxstyle.h>

#include <QApplication>
#include <QFile>
#include <QPalette>
#include <QColor>

void ApplyFluxStyle(QApplication& app)
{
    QPalette pal = app.palette();
    pal.setColor(QPalette::Window, QColor(0x07, 0x08, 0x0c));
    pal.setColor(QPalette::WindowText, QColor(0xe8, 0xed, 0xf7));
    pal.setColor(QPalette::Base, QColor(0x0b, 0x0e, 0x14));
    pal.setColor(QPalette::AlternateBase, QColor(0x10, 0x13, 0x1b));
    pal.setColor(QPalette::Text, QColor(0xe8, 0xed, 0xf7));
    pal.setColor(QPalette::Button, QColor(0x16, 0x1b, 0x26));
    pal.setColor(QPalette::ButtonText, QColor(0xe8, 0xed, 0xf7));
    pal.setColor(QPalette::Highlight, QColor(0x1b, 0x6f, 0xd6));
    pal.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    pal.setColor(QPalette::ToolTipBase, QColor(0x16, 0x1b, 0x26));
    pal.setColor(QPalette::ToolTipText, QColor(0xe8, 0xed, 0xf7));
    pal.setColor(QPalette::Link, QColor(0x3a, 0xa0, 0xff));
    pal.setColor(QPalette::PlaceholderText, QColor(0x8b, 0x95, 0xab));
    app.setPalette(pal);

    QFile f(QStringLiteral(":/flux/theme"));
    if (f.open(QFile::ReadOnly | QFile::Text)) {
        app.setStyleSheet(QString::fromUtf8(f.readAll()));
    }
}
