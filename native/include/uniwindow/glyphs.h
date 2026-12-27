#pragma once
// Значки для трея и меню, нарисованные QPainter (QML и окно не нужны).
#include <QByteArray>
#include <QColor>
#include <QIcon>
#include <QPixmap>
#include <QString>
#include <QStringList>

namespace uni {

namespace glyphs {

inline const QColor accent{0xFF, 0xB4, 0x5E};
inline const QColor text{0xF4, 0xF7, 0xFC};
inline const QColor muted{0x6E, 0x7A, 0x8E};
inline const QColor danger{0xFF, 0x7A, 0x7A};
inline const QColor tileColor{0x12, 0x18, 0x24};

const QStringList& names();
QPixmap glyph(const QString& name, const QColor& color = text, int size = 64);
// Значок приложения: тёмная плитка с рисунком или буквой.
QPixmap tile(const QString& name, const QString& letter = QStringLiteral("U"),
             const QColor& color = accent, int size = 128);

}  // namespace glyphs

// Значок из имени, пути, data:-URL, байтов, QPixmap или QIcon.
class IconSource {
public:
    IconSource() = default;
    IconSource(const QString& nameOrPath) : text_(nameOrPath) {}
    IconSource(const char* nameOrPath) : text_(QString::fromUtf8(nameOrPath)) {}
    IconSource(const QByteArray& bytes) : bytes_(bytes) {}
    IconSource(const QPixmap& pixmap) : pixmap_(pixmap) {}
    IconSource(const QIcon& icon) : icon_(icon) {}

    bool isEmpty() const { return text_.isEmpty() && bytes_.isEmpty() && pixmap_.isNull() && icon_.isNull(); }
    // Неизвестное имя или несуществующий файл -> std::invalid_argument.
    QIcon icon(const QColor& color = glyphs::text, bool appTile = false) const;
    // Пустой QPixmap, если не получилось.
    QPixmap pixmap() const;
    // Для сравнения "обложка не изменилась".
    bool sameAs(const IconSource& other) const;

private:
    QString text_;
    QByteArray bytes_;
    QPixmap pixmap_;
    QIcon icon_;
};

}  // namespace uni
