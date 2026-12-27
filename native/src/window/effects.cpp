#include "effects.h"

#include <QColor>
#include <QPainterPath>
#include <QPolygon>
#include <algorithm>

namespace uni::effects {

QRegion roundedRegion(int width, int height, int radius) {
    width = std::max(1, width);
    height = std::max(1, height);
    const double r = std::max(0.0, std::min(double(radius), std::min(width, height) / 2.0));
    QPainterPath path;
    path.addRoundedRect(QRectF(0, 0, width, height), r, r);
    return QRegion(path.toFillPolygon().toPolygon());
}

void applyRounding(QQuickWindow* window, bool rounded) {
    bool wanted = rounded && !qEnvironmentVariableIntValue("UNIWINDOW_NO_WINDOW_MASK");
#ifdef Q_OS_WIN
    // Стекло в QML уже скруглено и сглажено; SetWindowRgn добавляет только зубчатые края.
    wanted = wanted && qEnvironmentVariableIntValue("UNIWINDOW_WINDOW_MASK");
#endif
    if (wanted && window->width() > 0 && window->height() > 0)
        window->setMask(roundedRegion(window->width(), window->height()));
    else
        window->setMask(QRegion());
}

void prepareWindow(QQuickWindow* window, const QString& title) {
    window->setFlags(Qt::Window | Qt::FramelessWindowHint);
    window->setColor(QColor(0, 0, 0, 0));
    QSurfaceFormat format = window->format();
    format.setAlphaBufferSize(8);
    window->setFormat(format);
    window->setTitle(title);
}

}  // namespace uni::effects
