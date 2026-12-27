#include "graphics.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QQuickWindow>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace uni::gfx {

namespace {
constexpr const char* kBackendEnv = "QSG_RHI_BACKEND";
constexpr const char* kRedirectionEnv = "QT_QPA_DISABLE_REDIRECTION_SURFACE";
constexpr const char* kRedirectionMark = "UNIWINDOW_NO_REDIRECTION";   // выставили мы, а не пользователь

#ifdef Q_OS_WIN
constexpr bool kWindows = true;

std::optional<std::pair<QString, QString>> primaryDisplay() {
    for (DWORD index = 0;; ++index) {
        DISPLAY_DEVICEW device{};
        device.cb = sizeof(device);
        if (!EnumDisplayDevicesW(nullptr, index, &device, 0)) break;
        if ((device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) &&
            (device.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP))
            return std::make_pair(QString::fromWCharArray(device.DeviceString),
                                  QString::fromWCharArray(device.DeviceID));
    }
    return std::nullopt;
}
#else
constexpr bool kWindows = false;

QString readText(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromLatin1(file.readAll()).trimmed() : QString();
}

// PCI-идентификаторы GPU, к которому подключён основной экран (эвристика по sysfs).
std::optional<std::pair<int, int>> primaryDrm() {
    const QString drm = QStringLiteral("/sys/class/drm");
    static const QStringList prefixes = {"EDP", "LVDS", "DSI", "HDMI", "DP", "DVI", "VGA"};
    int best = 1000;
    QString card;
    for (const QString& name : QDir(drm).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (!name.startsWith("card") || !name.contains('-')) continue;
        if (readText(drm + '/' + name + "/status") != "connected") continue;
        const QString connector = name.section('-', 1).toUpper();
        int priority = 99;
        for (int i = 0; i < prefixes.size(); ++i)
            if (connector.startsWith(prefixes[i])) { priority = i; break; }
        if (priority < best) {
            best = priority;
            card = name.section('-', 0, 0);
        }
    }
    if (card.isEmpty()) return std::nullopt;
    bool a = false, b = false;
    const int vendor = readText(drm + '/' + card + "/device/vendor").toInt(&a, 16);
    const int device = readText(drm + '/' + card + "/device/device").toInt(&b, 16);
    if (!a || !b) return std::nullopt;
    return std::make_pair(vendor, device);
}
#endif
}  // namespace

bool windowsDisplayPrefersOpengl(const QString& deviceId) {
    // Direct3D 11 на дисплейном адаптере NVIDIA теряет попиксельную прозрачность окна.
    return deviceId.contains(QLatin1String("VEN_10DE"), Qt::CaseInsensitive);
}

QStringList buildChain(const QString& preference, bool windows, const QString& displayDeviceId, QStringList* notes) {
    QStringList chain;
    auto add = [&](const QString& api, const QString& why = QString()) {
        if (chain.contains(api)) return;
        chain << api;
        if (notes && !why.isEmpty()) *notes << why;
    };
    if (preference != "auto") add(preference, preference + " requested with --gfx");
    if (preference == "software") return chain;
    if (windows && windowsDisplayPrefersOpengl(displayDeviceId))
        add("opengl", "NVIDIA display adapter prefers OpenGL: Direct3D 11 renders the translucent window opaque there");
    add(windows ? "d3d11" : "opengl", "platform default");
    if (windows) {
        for (const char* api : {"opengl", "d3d12", "vulkan"}) add(api);
    } else {
        add("vulkan");
    }
    add("software");
    return chain;
}

Selection configure(const QString& requested) {
    Selection s;
    s.requested = requested.trimmed().toLower();
    if (!QStringList{"auto", "vulkan", "d3d11", "d3d12", "opengl", "software"}.contains(s.requested))
        s.requested = "auto";

#ifdef Q_OS_LINUX
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        if (!qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) {
            qputenv("QT_QPA_PLATFORM", "wayland;xcb");
            s.notes << "Qt platform: wayland;xcb (Wayland preferred with X11 fallback)";
        } else if (!qEnvironmentVariableIsEmpty("DISPLAY")) {
            qputenv("QT_QPA_PLATFORM", "xcb");
            s.notes << "Qt platform: xcb";
        }
    }
#endif
    // Свои делегаты контролов рассчитаны на стиль Basic.
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");

    QString displayId;
#ifdef Q_OS_WIN
    if (const auto display = primaryDisplay()) {
        displayId = display->second;
        s.notes << QStringLiteral("Primary display adapter (User32): %1 [%2]").arg(display->first, display->second);
    } else {
        s.notes << "Windows did not report a primary display adapter";
    }
#else
    if (const auto ids = primaryDrm())
        s.notes << QStringLiteral("Primary DRM GPU (sysfs heuristic): vendor 0x%1, device 0x%2")
                       .arg(ids->first, 4, 16, QLatin1Char('0')).arg(ids->second, 4, 16, QLatin1Char('0'));
    else
        s.notes << "Could not determine primary DRM GPU from sysfs";
#endif

    QStringList why;
    s.chain = buildChain(s.requested, kWindows, displayId, &why);
    for (const QString& line : why) s.notes << "Graphics priority: " + line;
    s.notes << "Graphics candidates: " + s.chain.join(" > ");
    s.attempt = std::clamp(qEnvironmentVariableIntValue(kAttemptEnv), 0, int(s.chain.size()) - 1);
    s.backend = s.chain.at(s.attempt);
    if (s.attempt)
        s.notes << QStringLiteral("%1 did not start; falling back to %2").arg(s.chain.at(s.attempt - 1), s.backend);

    if (s.backend == "software") {
        qputenv("QT_QUICK_BACKEND", "software");
        qunsetenv(kBackendEnv);
    } else {
        qunsetenv("QT_QUICK_BACKEND");
        qputenv(kBackendEnv, s.backend.toLatin1());
    }

    // Direct3D выводится через DirectComposition поверх GDI-поверхности окна; Windows рисует
    // в неё классическую рамку, и она видна сквозь прозрачное окно. Без поверхности рисовать негде.
    if (qEnvironmentVariableIsSet(kRedirectionMark)) {     // унаследовано от перезапуска
        qunsetenv(kRedirectionMark);
        qunsetenv(kRedirectionEnv);
    }
    if (kWindows && (s.backend == "d3d11" || s.backend == "d3d12") && !qEnvironmentVariableIsSet(kRedirectionEnv)) {
        qputenv(kRedirectionEnv, "1");
        qputenv(kRedirectionMark, "1");
    }
    qInfo().noquote() << "Graphics backend:" << s.backend << "(requested" << s.requested + ")";
    return s;
}

void applyToQt(const Selection& s) {
    using Api = QSGRendererInterface;
    if (s.backend == "vulkan") QQuickWindow::setGraphicsApi(Api::Vulkan);
    else if (s.backend == "opengl") QQuickWindow::setGraphicsApi(Api::OpenGL);
    else if (s.backend == "d3d11") QQuickWindow::setGraphicsApi(Api::Direct3D11);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    else if (s.backend == "d3d12") QQuickWindow::setGraphicsApi(Api::Direct3D12);
#endif
    // software выбирается переменной QT_QUICK_BACKEND до создания приложения
}

}  // namespace uni::gfx
