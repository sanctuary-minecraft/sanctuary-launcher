// SPDX-License-Identifier: GPL-3.0-only
#include "SanctuaryWordmark.h"
#include <QPainter>

static void initializeWordmarkResources() { Q_INIT_RESOURCE(sanctuary); }

SanctuaryWordmark::SanctuaryWordmark(QWidget* parent, int width) : QLabel(parent)
{
    initializeWordmarkResources();
    const QPixmap source(":/sanctuary/wordmark.png");
    setPixmap(source);
    setFixedSize(width, source.isNull() ? 30 : qRound(double(width) * source.height() / source.width()));
    setAccessibleName("Sanctuary");
}

void SanctuaryWordmark::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(contentsRect(), pixmap());
}
