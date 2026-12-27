#include "uniwindow/features.h"

#include <stdexcept>

namespace uni {

WindowFeatures::WindowFeatures()
    : values_{{"resizable_width", true}, {"resizable_height", true}, {"movable", true}, {"minimizable", true},
              {"maximizable", true}, {"fullscreen", true}, {"closable", true}, {"always_on_top", false},
              {"snap", true}, {"settings_button", true}, {"title_bar", true}, {"drag_and_drop", true}} {}

bool WindowFeatures::get(const QString& name) const {
    const auto it = values_.constFind(name);
    if (it == values_.constEnd()) throw std::invalid_argument("unknown window feature: " + name.toStdString());
    return it->toBool();
}

void WindowFeatures::set(const QString& name, bool value) {
    if (get(name) == value) return;
    values_.insert(name, value);
    if (listener_) listener_(name);
}

QVariantMap WindowFeatures::toMap() const {
    QVariantMap map = values_;
    map.insert("can_maximize", canMaximize());
    return map;
}

}  // namespace uni
