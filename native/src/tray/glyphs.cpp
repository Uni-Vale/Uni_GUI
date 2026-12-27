#include "uniwindow/glyphs.h"

#include <QFileInfo>
#include <QFont>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <stdexcept>

namespace uni {
namespace glyphs {
namespace {

// Значок name в квадрате 24x24.
void draw(QPainter& p, const QString& name, const QColor& color) {
    const QPen pen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    auto stroke = [&] { p.setPen(pen); p.setBrush(Qt::NoBrush); };
    auto fill = [&] { p.setPen(Qt::NoPen); p.setBrush(color); };
    auto line = [&](double x1, double y1, double x2, double y2) {
        stroke();
        p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
    };
    auto poly = [&](std::initializer_list<QPointF> points, bool solid = false, bool close = true) {
        if (solid) fill(); else stroke();
        const QPolygonF shape{QList<QPointF>(points)};
        if (close) p.drawPolygon(shape); else p.drawPolyline(shape);
    };
    auto circle = [&](double x, double y, double r, bool solid = false) {
        if (solid) fill(); else stroke();
        p.drawEllipse(QPointF(x, y), r, r);
    };
    auto rect = [&](double x, double y, double w, double h, bool solid = false, double radius = 1.0) {
        if (solid) fill(); else stroke();
        p.drawRoundedRect(QRectF(x, y, w, h), radius, radius);
    };

    if (name == "play") {
        poly({{8, 4.5}, {20, 12}, {8, 19.5}}, true);
    } else if (name == "pause") {
        rect(7, 5, 3.6, 14, true);
        rect(13.4, 5, 3.6, 14, true);
    } else if (name == "stop") {
        rect(6.5, 6.5, 11, 11, true);
    } else if (name == "next") {
        poly({{5, 5}, {15.5, 12}, {5, 19}}, true);
        rect(17, 5, 2.6, 14, true);
    } else if (name == "prev") {
        poly({{19, 5}, {8.5, 12}, {19, 19}}, true);
        rect(4.4, 5, 2.6, 14, true);
    } else if (name == "volume" || name == "speaker" || name == "mute") {
        poly({{3, 9.5}, {7, 9.5}, {12, 5}, {12, 19}, {7, 14.5}, {3, 14.5}}, true);
        if (name == "mute") {
            line(15.5, 9, 21, 15);
            line(21, 9, 15.5, 15);
        } else {
            stroke();
            p.drawArc(QRectF(9, 7.5, 9, 9), -50 * 16, 100 * 16);
            p.drawArc(QRectF(6.5, 4.5, 15, 15), -50 * 16, 100 * 16);
        }
    } else if (name == "close") {
        line(6, 6, 18, 18);
        line(6, 18, 18, 6);
    } else if (name == "plus") {
        line(12, 5, 12, 19);
        line(5, 12, 19, 12);
    } else if (name == "minimize") {
        line(5, 12, 19, 12);
    } else if (name == "check") {
        poly({{5, 12.5}, {10, 17.5}, {19.5, 7}}, false, false);
    } else if (name == "dot") {
        circle(12, 12, 4, true);
    } else if (name == "folder") {
        poly({{3.5, 19}, {3.5, 6}, {9.5, 6}, {11.5, 8.5}, {20.5, 8.5}, {20.5, 19}});
    } else if (name == "copy") {
        rect(8, 8, 12, 12, false, 2);
        poly({{5, 16}, {4, 15}, {4, 4}, {15, 4}, {16, 5}}, false, false);
    } else if (name == "download") {
        poly({{5, 15}, {5, 19}, {19, 19}, {19, 15}}, false, false);
        line(12, 4, 12, 14);
        poly({{7.8, 10.6}, {12, 14.8}, {16.2, 10.6}}, false, false);
    } else if (name == "settings") {
        circle(12, 12, 3.2);
        circle(12, 12, 6.6);
        for (int i = 0; i < 8; ++i) {
            const double a = i * std::numbers::pi / 4;
            line(12 + std::cos(a) * 6.6, 12 + std::sin(a) * 6.6, 12 + std::cos(a) * 9.4, 12 + std::sin(a) * 9.4);
        }
    } else if (name == "power") {
        stroke();
        p.drawArc(QRectF(4.5, 5, 15, 15), 125 * 16, 290 * 16);
        line(12, 3, 12, 11);
    } else if (name == "info") {
        circle(12, 12, 8.5);
        line(12, 11, 12, 16);
        circle(12, 7.8, 1.2, true);
    } else if (name == "clock") {
        circle(12, 12, 8);
        line(12, 7.5, 12, 12);
        line(12, 12, 16, 14);
    } else if (name == "image") {
        rect(3.5, 5, 17, 14);
        circle(15.5, 9.5, 1.7, true);
        poly({{4, 18}, {9, 12}, {12.5, 16}, {15, 13.5}, {20, 18}}, false, false);
    } else if (name == "window") {
        rect(3.5, 5, 17, 14, false, 2.5);
        line(3.5, 9, 20.5, 9);
    } else if (name == "queue") {
        line(4, 7, 20, 7);
        line(4, 12, 20, 12);
        line(4, 17, 14, 17);
    }
}

QPixmap canvas(int size) {
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    return pixmap;
}

void require(const QString& name) {
    if (!names().contains(name)) throw std::invalid_argument("unknown glyph: " + name.toStdString());
}

}  // namespace

const QStringList& names() {
    static const QStringList list = {"play", "pause", "stop", "next", "prev", "volume", "speaker", "mute",
                                     "close", "plus", "minimize", "check", "dot", "folder", "copy", "download",
                                     "settings", "power", "info", "clock", "image", "window", "queue"};
    return list;
}

QPixmap glyph(const QString& name, const QColor& color, int size) {
    require(name);
    QPixmap pixmap = canvas(size);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 24.0, size / 24.0);
    draw(p, name, color);
    return pixmap;
}

QPixmap tile(const QString& name, const QString& letter, const QColor& color, int size) {
    if (!name.isEmpty()) require(name);
    QPixmap pixmap = canvas(size);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(tileColor);
    p.drawRoundedRect(QRectF(0, 0, size, size), size * 0.24, size * 0.24);
    if (!name.isEmpty()) {
        p.translate(size * 0.12, size * 0.12);
        p.scale(size * 0.76 / 24, size * 0.76 / 24);
        draw(p, name, color);
    } else {
        QFont font;
        font.setPixelSize(int(size * 0.66));
        font.setWeight(QFont::Bold);
        p.setFont(font);
        p.setPen(color);
        p.drawText(QRectF(0, 0, size, size), Qt::AlignCenter,
                   (letter.isEmpty() ? QStringLiteral("U") : letter.left(1)).toUpper());
    }
    return pixmap;
}

}  // namespace glyphs

QPixmap IconSource::pixmap() const {
    if (!pixmap_.isNull()) return pixmap_;
    if (!icon_.isNull()) return icon_.pixmap(128, 128);
    QPixmap out;
    if (!bytes_.isEmpty()) {
        out.loadFromData(bytes_);
    } else if (text_.startsWith(QLatin1String("data:")) && text_.contains(QLatin1Char(','))) {
        out.loadFromData(QByteArray::fromBase64(text_.section(QLatin1Char(','), 1).toLatin1()));
    } else if (!text_.isEmpty()) {
        out.load(text_);
    }
    return out;
}

QIcon IconSource::icon(const QColor& color, bool appTile) const {
    if (isEmpty()) return {};
    if (!icon_.isNull()) return icon_;
    if (!text_.isEmpty() && glyphs::names().contains(text_))
        return QIcon(appTile ? glyphs::tile(text_) : glyphs::glyph(text_, color));
    if (!text_.isEmpty() && !text_.startsWith(QLatin1String("data:"))) {
        if (!QFileInfo(text_).isFile())
            throw std::invalid_argument("icon: not a file and not a glyph name: " + text_.toStdString());
        return QIcon(text_);
    }
    return QIcon(pixmap());
}

bool IconSource::sameAs(const IconSource& other) const {
    return text_ == other.text_ && bytes_ == other.bytes_ && pixmap_.cacheKey() == other.pixmap_.cacheKey() &&
           icon_.cacheKey() == other.icon_.cacheKey();
}

}  // namespace uni
