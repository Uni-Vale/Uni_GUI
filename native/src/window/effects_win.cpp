// Windows: без системной подложки (blur рисуется внутри окна) и системные анимации для окна без рамки.
//
// DWM анимирует сворачивание, а Windows даёт прилипание и Win+стрелки только окнам с заголовком и
// рамкой. Нужные биты стиля добавляются, а саму рамку не даём нарисовать:
//   * нет WS_SYSMENU - нет системных кнопок и значка;
//   * неклиентская отрисовка DWM выключена;
//   * неклиентские сообщения обрабатываются здесь, клиентская область - всё окно.
#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QDebug>
#include <QMargins>
#include <QTimer>
#include <cstring>
#include <memory>

#include <windows.h>

#include "effects.h"

namespace uni::effects {

namespace {
constexpr LONG_PTR kCaption = 0x00C00000, kSysmenu = 0x00080000, kThickframe = 0x00040000,
                   kMinimizeBox = 0x00020000, kMaximizeBox = 0x00010000;
constexpr UINT kNcUahDrawCaption = 0x00AE, kNcUahDrawFrame = 0x00AF;

struct Allow { bool thickframe = true, maximize = true, minimize = true; } allow;
std::function<void()> reapply;

using SetAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
SetAttribute dwmSetAttribute() {
    static const auto fn = [] {
        HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
        return dwm ? reinterpret_cast<SetAttribute>(reinterpret_cast<void*>(
                         GetProcAddress(dwm, "DwmSetWindowAttribute"))) : nullptr;
    }();
    return fn;
}
void setAttribute(HWND hwnd, DWORD attribute, DWORD value) {
    if (auto fn = dwmSetAttribute()) fn(hwnd, attribute, &value, sizeof(value));   // старые сборки игнорируют
}

LONG_PTR frameStyle(LONG_PTR style) {
    LONG_PTR bits = 0;
    if (allow.thickframe) bits |= kThickframe;
    if (allow.maximize) bits |= kMaximizeBox;
    if (allow.minimize) bits |= kMinimizeBox;
    style &= ~(kThickframe | kMaximizeBox | kMinimizeBox | kSysmenu);
    return style | kCaption | bits;
}

void applyFrameStyle(HWND hwnd) {
    setAttribute(hwnd, 2 /*DWMWA_NCRENDERING_POLICY*/, 1 /*DWMNCRP_DISABLED*/);
    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    const LONG_PTR wanted = frameStyle(style);
    if (wanted == style) return;
    qDebug() << "Frame style was" << Qt::hex << style << "- restoring" << wanted;
    SetWindowLongPtrW(hwnd, GWL_STYLE, wanted);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

// Qt выводит поля рамки из стиля; сообщаем, что видимой рамки нет.
void setFrameMargins(QQuickWindow* window, HWND hwnd) {
    RECT rect{0, 0, 0, 0};
    AdjustWindowRectEx(&rect, DWORD(GetWindowLongPtrW(hwnd, GWL_STYLE)), FALSE,
                       DWORD(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)));
    window->setProperty("_q_windowsCustomMargins",
                        QVariant::fromValue(QMargins(rect.left, rect.top, -rect.right, -rect.bottom)));
}

class FrameFilter : public QAbstractNativeEventFilter {
public:
    explicit FrameFilter(HWND target) : target_(target) {}
    bool nativeEventFilter(const QByteArray& type, void* message, qintptr* result) override {
        if (type != "windows_generic_MSG") return false;
        const MSG* msg = static_cast<const MSG*>(message);
        if (msg->hwnd != target_) return false;
        switch (msg->message) {
        case WM_ACTIVATE:
            ensureFrameStyle();                           // дальше обрабатывает Windows
            return false;
        case WM_SYSCOMMAND:
            if ((msg->wParam & 0xFFF0) == SC_MINIMIZE || (msg->wParam & 0xFFF0) == SC_RESTORE) ensureFrameStyle();
            return false;
        case WM_NCCALCSIZE:
            if (msg->wParam && IsZoomed(target_)) {      // развёрнутое окно с рамкой вылезает за экран
                MONITORINFO info{};
                info.cbSize = sizeof(info);
                if (GetMonitorInfoW(MonitorFromWindow(target_, MONITOR_DEFAULTTONEAREST), &info))
                    std::memcpy(reinterpret_cast<void*>(msg->lParam), &info.rcWork, sizeof(RECT));
            }
            *result = 0;                                  // клиентская область == всё окно
            return true;
        case WM_NCACTIVATE:
            *result = 1;                                  // активировать, рамку не рисовать
            return true;
        case WM_NCPAINT:
        case kNcUahDrawCaption:
        case kNcUahDrawFrame:
            *result = 0;
            return true;
        default:
            return false;
        }
    }
private:
    HWND target_;
};
std::unique_ptr<FrameFilter> filter;
}  // namespace

QString applyNativeBlur(QQuickWindow* window) {
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd && !qEnvironmentVariableIntValue("UNIWINDOW_NO_NATIVE_BLUR")) {
        setAttribute(hwnd, 20, 1);            // тёмный режим
        setAttribute(hwnd, 33, 1);            // без системного скругления: форма - из альфы QML
        setAttribute(hwnd, 34, 0xFFFFFFFEu);  // без 1px рамки
    }
    return "in-app";
}

void ensureFrameStyle() {
    if (reapply) reapply();
}

void setFrameFeatures(bool thickframe, bool maximize, bool minimize) {
    allow = {thickframe, maximize, minimize};
    if (reapply) reapply();
}

bool enableNativeFrame(QQuickWindow* window, const QString& backend) {
    const QString flag = qEnvironmentVariable("UNIWINDOW_NATIVE_FRAME", "1").trimmed().toLower();
    if (flag == "0" || flag == "false" || flag == "no") return false;
    if (backend != "d3d11" && backend != "d3d12") {
        qInfo().noquote() << "Native window animations are off with the" << backend << "renderer";
        return false;
    }
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd) return false;
    if (filter) qApp->removeNativeEventFilter(filter.get());
    filter = std::make_unique<FrameFilter>(hwnd);
    qApp->installNativeEventFilter(filter.get());

    const auto apply = [window] {
        // полный экран - собственный popup-стиль Qt, его не трогаем
        if (window->windowStates() & Qt::WindowFullScreen) return;
        HWND handle = reinterpret_cast<HWND>(window->winId());
        applyFrameStyle(handle);
        setFrameMargins(window, handle);
    };
    apply();
    reapply = apply;
    // Qt переписывает стиль вокруг полного экрана и при пересоздании окна
    QObject::connect(window, &QWindow::windowStateChanged, window, [window, apply] { QTimer::singleShot(0, window, apply); });
    QObject::connect(window, &QWindow::visibleChanged, window, [window, apply] { QTimer::singleShot(0, window, apply); });
    QObject::connect(window, &QObject::destroyed, qApp, [] {
        reapply = {};
        if (filter) qApp->removeNativeEventFilter(filter.get());
        filter.reset();
    });
    return true;
}

}  // namespace uni::effects
