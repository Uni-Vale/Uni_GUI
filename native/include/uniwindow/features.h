#pragma once
// Переключатели функций окна. Меняются до run() и на лету: app.features().set("movable", false).
#include <QString>
#include <QVariantMap>
#include <functional>

namespace uni {

// Имена флагов:
//   resizable_width, resizable_height - изменение размера по оси
//   movable, minimizable, maximizable, fullscreen, closable
//   always_on_top (по умолчанию false), snap (Windows), settings_button, title_bar, drag_and_drop
class WindowFeatures {
public:
    WindowFeatures();
    bool get(const QString& name) const;                 // неизвестное имя -> std::invalid_argument
    void set(const QString& name, bool value);
    bool resizable() const { return get("resizable_width") || get("resizable_height"); }
    // Развёрнутое окно меняет оба размера, поэтому нужны обе оси.
    bool canMaximize() const { return get("maximizable") && get("resizable_width") && get("resizable_height"); }
    QVariantMap toMap() const;                           // то, что видит QML
    void setListener(std::function<void(const QString&)> listener) { listener_ = std::move(listener); }

private:
    QVariantMap values_;
    std::function<void(const QString&)> listener_;
};

}  // namespace uni
