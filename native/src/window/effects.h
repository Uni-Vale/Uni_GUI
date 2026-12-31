#pragma once
// Прозрачность, скругление и системные эффекты окна.
#include <QQuickWindow>
#include <QRegion>
#include <QString>

namespace uni::effects {

inline constexpr int kCornerRadius = 24;          // то же, что Theme.radiusLarge в QML

QRegion roundedRegion(int width, int height, int radius = kCornerRadius);
void applyRounding(QQuickWindow* window, bool rounded);
void prepareWindow(QQuickWindow* window, const QString& title);   // до show()
QString applyNativeBlur(QQuickWindow* window);    // режим: "in-app" | "kwin-x11"

// Windows: системные анимации и прилипание для окна без рамки. На других системах - нет.
bool enableNativeFrame(QQuickWindow* window, const QString& backend);
void setFrameFeatures(bool thickframe, bool maximize, bool minimize);
// Windows: вернуть потерянный стиль рамки, иначе следующее сворачивание пройдёт без анимации.
void ensureFrameStyle();

}  // namespace uni::effects
