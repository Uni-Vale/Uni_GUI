// Linux. Wayland не даёт клиенту стандартного запроса blur; KWin/X11 - свойство _KDE_NET_WM_BLUR_BEHIND_REGION.
#include <QDebug>
#include <QGuiApplication>
#include <dlfcn.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "effects.h"

namespace uni::effects {

namespace {
struct Cookie { unsigned int sequence; };
struct AtomReply { uint8_t type, pad; uint16_t sequence; uint32_t length, atom; };

bool kwinX11Blur(QQuickWindow* window) {
#if QT_CONFIG(xcb)
    auto* x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    void* connection = x11 ? static_cast<void*>(x11->connection()) : nullptr;
    void* lib = connection ? dlopen("libxcb.so.1", RTLD_LAZY) : nullptr;
    if (!lib) return false;
    auto intern = reinterpret_cast<Cookie (*)(void*, uint8_t, uint16_t, const char*)>(dlsym(lib, "xcb_intern_atom"));
    auto reply = reinterpret_cast<AtomReply* (*)(void*, Cookie, void**)>(dlsym(lib, "xcb_intern_atom_reply"));
    auto change = reinterpret_cast<Cookie (*)(void*, uint8_t, uint32_t, uint32_t, uint32_t, uint8_t, uint32_t,
                                              const void*)>(dlsym(lib, "xcb_change_property"));
    auto flush = reinterpret_cast<int (*)(void*)>(dlsym(lib, "xcb_flush"));
    if (!intern || !reply || !change || !flush) return false;
    auto atom = [&](const char* name) -> uint32_t {
        AtomReply* r = reply(connection, intern(connection, 0, uint16_t(std::strlen(name)), name), nullptr);
        const uint32_t value = r ? r->atom : 0;
        std::free(r);
        return value;
    };
    const uint32_t property = atom("_KDE_NET_WM_BLUR_BEHIND_REGION"), cardinal = atom("CARDINAL");
    if (!property || !cardinal) return false;
    std::vector<uint32_t> values;                 // скруглённая область, чтобы blur не вылезал в углы
    for (const QRect& r : roundedRegion(window->width(), window->height()))
        values.insert(values.end(), {uint32_t(r.x()), uint32_t(r.y()), uint32_t(r.width()), uint32_t(r.height())});
    change(connection, 0, uint32_t(window->winId()), property, cardinal, 32, uint32_t(values.size()), values.data());
    flush(connection);
    return true;
#else
    Q_UNUSED(window)
    return false;
#endif
}
}  // namespace

QString applyNativeBlur(QQuickWindow* window) {
    if (qEnvironmentVariableIntValue("UNIWINDOW_NO_NATIVE_BLUR")) return "in-app";
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
    if (QGuiApplication::platformName() == "xcb" && (desktop.contains("kde") || desktop.contains("plasma")) &&
        kwinX11Blur(window))
        return "kwin-x11";
    return "in-app";
}

bool enableNativeFrame(QQuickWindow*, const QString&) { return false; }
void setFrameFeatures(bool, bool, bool) {}
void ensureFrameStyle() {}

}  // namespace uni::effects
