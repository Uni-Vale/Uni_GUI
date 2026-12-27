#pragma once
// Выбор графического бэкенда Qt: только сведения от ОС, без инициализации Vulkan/D3D/OpenGL.
#include <QString>
#include <QStringList>
#include <optional>

namespace uni::gfx {

struct Selection {
    QString requested, backend;     // backend: vulkan|d3d11|d3d12|opengl|software
    QStringList notes, chain;       // chain - кандидаты по убыванию приоритета
    int attempt = 0;
};

inline constexpr const char* kAttemptEnv = "UNIWINDOW_GFX_ATTEMPT";

bool windowsDisplayPrefersOpengl(const QString& deviceId);
QStringList buildChain(const QString& preference, bool windows, const QString& displayDeviceId,
                       QStringList* notes = nullptr);
// До создания QApplication: выбирает бэкенд и настраивает окружение.
Selection configure(const QString& preference);
// После создания приложения: QQuickWindow::setGraphicsApi.
void applyToQt(const Selection& selection);

}  // namespace uni::gfx
