#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QScreen>
#include <QSysInfo>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <random>

#ifdef UNIWINDOW_HAS_RHI
#include <rhi/qrhi.h>
#endif
#ifdef Q_OS_WIN
#include <shobjidl.h>
#endif

#include "bridge.h"
#include "effects.h"
#include "graphics.h"
#include "uniwindow/app.h"
#include "uniwindow/instance.h"
#include "uniwindow/settings.h"

static void initResources() { Q_INIT_RESOURCE(uniwindow_qml); }

namespace uni {

namespace {
struct Aero { const char* key; const char* label; double fallback; };
constexpr Aero kAero[] = {
    {"aero_haze", "Дымка", 0.60}, {"aero_scatter", "Рассеяние", 0.60}, {"aero_warmth", "Температура света", 0.50},
    {"aero_grain", "Зерно", 0.50}, {"aero_blur", "Мягкость дымки", 0.75}, {"aero_rim", "Кромка", 0.55},
    {"aero_shine", "Блик", 0.60}, {"aero_flow", "Дрейф", 0.50}, {"aero_veil", "Вуаль", 0.50}};

QVariantMap viewDefaults() {
    QVariantMap map{{"ui_style", "standard"}, {"glass", true}, {"glass_opacity", 0.74}, {"blur", true},
                    {"rounded", true}, {"animations", true}, {"close_animation", true}};
    for (const Aero& a : kAero) map.insert(a.key, a.fallback);
    return map;
}

QUrl toUrl(const QString& path) {
    if (path.startsWith("qrc:")) return QUrl(path);
    return QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath());
}
}  // namespace

// Приватное состояние. Порядок полей важен: движок QML разрушается раньше моста.
struct App::Private : QObject {
    AppOptions options;
    gfx::Selection graphics;
    std::unique_ptr<Settings> settings;
    std::unique_ptr<SingleInstance> instance;
    std::unique_ptr<Bridge> bridge;
    std::unique_ptr<FileBrowser> browser;
    std::unique_ptr<Tray> tray;
    QList<Item*> aero;
    std::unique_ptr<QQmlApplicationEngine> engine;
    QPointer<QQuickWindow> window;
    QTimer* maskTimer = nullptr;

    QHash<QString, Action*> actions;
    QHash<QString, Item*> userItems;
    QList<QPair<QString, QObject*>> context;
    std::function<void(const QStringList&)> openCallback;
    QList<std::function<void(const QString&)>> stateCallbacks;
    QList<std::function<void(const QString&, const QVariant&)>> viewCallbacks;
    QList<std::function<void(const QVariantMap&)>> readyCallbacks;
    QString lastState, blurMode = "in-app";
    QSize lockedSize;
    bool claimed = false, forwarded = false;
    bool closeToTray = false, firstFrame = false, nativeFrame = false, quitting = false, startVisible = true;
    int pickCounter = 0, relaunch = 0;

    QString state() const {
        if (!window || !window->isVisible()) return "hidden";
        const Qt::WindowStates s = window->windowStates();
        if (s & Qt::WindowMinimized) return "minimized";
        if (s & Qt::WindowFullScreen) return "fullscreen";
        if (s & Qt::WindowMaximized) return "maximized";
        return "normal";
    }

    // -- ограничения окна -------------------------------------------------------
    void releaseLimits() {
        window->setMinimumSize(options.minSize);
        window->setMaximumSize(QSize(16777215, 16777215));
    }
    void applyLimits() {
        const QString now = state();
        if (!window || (now != "normal" && now != "hidden")) return;
        releaseLimits();
        const WindowFeatures& f = bridge->featureSet;
        if (!f.get("resizable_width")) {
            window->setMinimumWidth(lockedSize.width());
            window->setMaximumWidth(lockedSize.width());
        }
        if (!f.get("resizable_height")) {
            window->setMinimumHeight(lockedSize.height());
            window->setMaximumHeight(lockedSize.height());
        }
    }
    void updateFrame() {
        const WindowFeatures& f = bridge->featureSet;
        const bool snap = f.get("snap");
        effects::setFrameFeatures(snap && f.resizable(), snap && f.canMaximize(), f.get("minimizable"));
    }
    void featureChanged(const QString& name) {
        Q_EMIT bridge->featuresChanged();
        if (!window) return;
        const WindowFeatures& f = bridge->featureSet;
        if (name == "resizable_width" || name == "resizable_height" || name == "maximizable") {
            if (!f.canMaximize() && state() == "maximized") window->showNormal();
            if (state() == "normal") lockedSize = window->size();
            applyLimits();
        }
        if (name == "fullscreen" && !f.get("fullscreen") && state() == "fullscreen") window->showNormal();
        if (name == "always_on_top") window->setFlag(Qt::WindowStaysOnTopHint, f.get("always_on_top"));
        updateFrame();
    }
    void stateChanged() {
        const QString now = state();
        // WM мог изменить состояние в обход кнопок (Win+Up, панель задач)
        if (now == "maximized" && !bridge->featureSet.canMaximize()) window->showNormal();
        else if (now == "minimized" && !bridge->featureSet.get("minimizable")) window->showNormal();
        else if (now == "normal") applyLimits();
        if (now != lastState) {
            lastState = now;
            for (const auto& callback : QList(stateCallbacks)) safeCall(callback, now);
        }
    }

    void applyMask() {
        if (!window) return;
        const bool full = window->windowStates() & (Qt::WindowMaximized | Qt::WindowFullScreen);
        effects::applyRounding(window, !full && bridge->viewValues.value("rounded").toBool() &&
                                           bridge->viewValues.value("ui_style").toString() != "eco");
        if (blurMode == "kwin-x11") effects::applyNativeBlur(window);
    }

    void restoreGeometry(bool* maximized) {
        const auto get = [this](const char* key, int fallback) {
            return settings->get("window", key, fallback).toInt();
        };
        const WindowFeatures& f = bridge->featureSet;
        int width = std::max(options.minSize.width(), get("width", options.size.width()));
        int height = std::max(options.minSize.height(), get("height", options.size.height()));
        if (!f.get("resizable_height")) height = options.size.height();
        window->resize(width, height);
        const int x = get("x", -1), y = get("y", -1);
        // позицию восстанавливаем, только если заголовок попадает на какой-то экран (на Wayland игнорируется)
        for (QScreen* screen : QGuiApplication::screens()) {
            if (screen->availableGeometry().contains(x + width / 2, y + 20)) {
                window->setPosition(x, y);
                break;
            }
        }
        *maximized = settings->get("window", "maximized", false).toBool();
    }
    void rememberGeometry() {
        if (!window) return;
        const Qt::WindowStates s = window->windowStates();
        if (s & (Qt::WindowFullScreen | Qt::WindowMinimized)) return;
        const bool maximized = s & Qt::WindowMaximized;
        settings->set("window", "maximized", maximized);
        if (maximized) return;
        settings->set("window", "width", window->width());
        settings->set("window", "height", window->height());
        settings->set("window", "x", window->x());
        settings->set("window", "y", window->y());
    }

    // Зерно Aerogel: генерируется один раз.
    QString grain() const {
        const QString path = QFileInfo(settings->path()).absolutePath() + "/grain.png";
        if (!QFileInfo::exists(path)) {
            std::mt19937 rng(20240607);
            std::normal_distribution<double> normal(0.0, 1.0);
            QImage image(128, 128, QImage::Format_ARGB32);
            for (int y = 0; y < 128; ++y)
                for (int x = 0; x < 128; ++x) {
                    const double noise = normal(rng);
                    const int tone = noise > 0 ? 255 : 0;
                    image.setPixel(x, y, qRgba(tone, tone, tone, std::min(255, int(std::abs(noise) * 46))));
                }
            image.save(path);
        }
        return path;
    }

    QVariantMap diagnostics() const {
        QVariantMap info{{"requested", graphics.requested}, {"selected", graphics.backend},
                         {"candidates", graphics.chain}, {"fallback", graphics.attempt > 0},
                         {"attempt", graphics.attempt}, {"notes", graphics.notes},
                         {"ready", false}, {"api", QVariant()}, {"gpu", QVariant()}, {"gpu_vendor", QVariant()},
                         {"gpu_vendor_id", QVariant()}, {"gpu_device_id", QVariant()}, {"gpu_type", QVariant()},
                         {"software", graphics.backend == "software"},
                         {"os", QSysInfo::prettyProductName() + " (" + QSysInfo::currentCpuArchitecture() + ")"},
                         {"qt", QString::fromLatin1(qVersion())}, {"qpa", QGuiApplication::platformName()},
                         {"screen", QVariant()}, {"scale", QVariant()}, {"refresh_hz", QVariant()},
                         {"alpha_bits", QVariant()}, {"blur", QVariant()}, {"native_frame", false}};
        if (!window) return info;
        if (QScreen* screen = window->screen()) {
            info["screen"] = QStringLiteral("%1x%2").arg(screen->size().width()).arg(screen->size().height());
            info["scale"] = window->devicePixelRatio();
            info["refresh_hz"] = std::round(screen->refreshRate() * 10) / 10;
        }
        info["alpha_bits"] = window->format().alphaBufferSize();
        info["blur"] = blurMode;
        info["native_frame"] = nativeFrame;
        info["ready"] = firstFrame;
        static const QHash<int, QString> apis = {
            {QSGRendererInterface::Software, "Software"}, {QSGRendererInterface::OpenVG, "OpenVG"},
            {QSGRendererInterface::OpenGL, "OpenGL"}, {QSGRendererInterface::Direct3D11, "Direct3D11"},
            {QSGRendererInterface::Vulkan, "Vulkan"}, {QSGRendererInterface::Metal, "Metal"},
            {QSGRendererInterface::Null, "Null"}};
        const int api = window->rendererInterface()->graphicsApi();
        info["api"] = apis.value(api, QStringLiteral("api %1").arg(api));
#ifdef UNIWINDOW_HAS_RHI
        if (graphics.backend != "software") {
            if (QRhi* rhi = window->rhi()) {
                const QRhiDriverInfo driver = rhi->driverInfo();
                info["api"] = QString::fromLatin1(rhi->backendName());
                info["gpu"] = QString::fromUtf8(driver.deviceName);
                info["gpu_vendor_id"] = qulonglong(driver.vendorId);
                info["gpu_device_id"] = qulonglong(driver.deviceId);
                static const QStringList kinds = {"unknown", "integrated", "discrete", "external", "virtual", "cpu"};
                info["gpu_type"] = kinds.value(int(driver.deviceType), "unknown");
                static const QHash<quint64, QString> vendors = {
                    {0x10DE, "NVIDIA"}, {0x1002, "AMD"}, {0x8086, "Intel"}, {0x1414, "Microsoft"},
                    {0x5143, "Qualcomm"}, {0x106B, "Apple"}, {0x10005, "Mesa"}};
                if (vendors.contains(driver.vendorId)) info["gpu_vendor"] = vendors.value(driver.vendorId);
            }
        }
#endif
        const QString gpu = info.value("gpu").toString().toLower();
        if (!gpu.isEmpty() && info.value("gpu_vendor").toString().isEmpty()) {
            const std::pair<const char*, const char*> markers[] = {
                {"nvidia", "NVIDIA"}, {"geforce", "NVIDIA"}, {"radeon", "AMD"}, {"amd", "AMD"},
                {"intel", "Intel"}, {"llvmpipe", "Mesa"}};
            for (const auto& [marker, vendor] : markers)
                if (gpu.contains(marker)) { info["gpu_vendor"] = vendor; break; }
        }
        return info;
    }

    void frameReady() {
        if (firstFrame) return;
        firstFrame = true;
        const QVariantMap info = diagnostics();
        qInfo().noquote() << "Renderer:" << info.value("api").toString() << "on" << info.value("gpu").toString();
        for (const auto& callback : std::exchange(readyCallbacks, {})) safeCall(callback, info);
    }

    void finishPick(const QStringList& paths, const QString& reason, const QString& label) {
        const PickHandle request = std::exchange(bridge->picker, nullptr);
        if (!request) return;
        if (!paths.isEmpty())
            settings->set("window", "dir_" + request->mode(),
                          request->mode() == "folder" ? paths.first() : QFileInfo(paths.first()).absolutePath());
        request->finish({paths, reason, label});
    }

    bool load() {
        initResources();
        engine = std::make_unique<QQmlApplicationEngine>();
        engine->addImportPath("qrc:/uniwindow");
        engine->setOutputWarningsToStandardError(false);
        quitting = false;
        // при разборке QML свойства уже null - это не ошибки
        connect(qApp, &QCoreApplication::aboutToQuit, engine.get(), [this] {
            quitting = true;
            rememberGeometry();
        });
        connect(engine.get(), &QQmlEngine::warnings, this, [this](const QList<QQmlError>& errors) {
            if (quitting) return;
            for (const QQmlError& error : errors) qWarning().noquote() << "QML:" << error.toString();
        });

        qDeleteAll(aero);
        aero.clear();
        QList<QObject*> aeroObjects;
        for (const Aero& a : kAero) {
            auto* item = new Item("slider", a.label, bridge->viewValues.value(a.key), this);
            item->hint = a.key;
            item->onChange = [this, key = QString(a.key)](const QVariant& v) { bridge->setView(key, v); };
            aero << item;
            aeroObjects << item;
        }
        browser = std::make_unique<FileBrowser>();
        engine->addImageProvider("uniThumb", new ThumbProvider);
        QQmlContext* root = engine->rootContext();
        root->setContextProperty("uniFs", browser.get());
        root->setContextProperty("uni", bridge.get());
        root->setContextProperty("uniAero", QVariant::fromValue(aeroObjects));
        root->setContextProperty("uniGrain", QUrl::fromLocalFile(grain()));
        root->setContextProperty("uniSoftware", graphics.backend == "software");
        for (const auto& [name, object] : context) {
            QQmlEngine::setObjectOwnership(object, QQmlEngine::CppOwnership);
            root->setContextProperty(name, object);
        }

        engine->load(QUrl("qrc:/uniwindow/UniKit/UniShell.qml"));
        window = engine->rootObjects().isEmpty() ? nullptr
                 : qobject_cast<QQuickWindow*>(engine->rootObjects().constFirst());
        if (!window) {
            qCritical("UniShell.qml failed to load (see QML warnings above)");
            return false;
        }
        bridge->window = window;
        bool maximized = false;
        restoreGeometry(&maximized);
        maximized = maximized && bridge->featureSet.canMaximize();
        lockedSize = window->size();
        applyLimits();
        connect(window, &QWindow::windowStateChanged, this, [this] { stateChanged(); });
        connect(window, &QWindow::visibleChanged, this, [this](bool visible) {
            stateChanged();
            if (!visible) rememberGeometry();
        });
        connect(window, &QQuickWindow::frameSwapped, this, [this] { frameReady(); }, Qt::QueuedConnection);
        connect(window, &QQuickWindow::sceneGraphError, this,
                [this](QQuickWindow::SceneGraphError, const QString& message) {
            qCritical().noquote() << "Scene graph error:" << message;
            if (graphics.attempt + 1 < graphics.chain.size()) {
                relaunch = graphics.attempt + 1;
                QCoreApplication::exit(0);
            }
        });
        effects::prepareWindow(window, options.title);
        if (bridge->featureSet.get("always_on_top")) window->setFlag(Qt::WindowStaysOnTopHint, true);
        blurMode = effects::applyNativeBlur(window);

        // Маска окна следует за тем же радиусом, что и QML (0 в развёрнутом окне).
        maskTimer = new QTimer(window);
        maskTimer->setSingleShot(true);
        maskTimer->setInterval(60);
        connect(maskTimer, &QTimer::timeout, this, [this] { applyMask(); });
        const auto restart = [this] { if (maskTimer && window) maskTimer->start(60); };
        connect(window, &QWindow::widthChanged, maskTimer, restart);
        connect(window, &QWindow::heightChanged, maskTimer, restart);
        connect(window, &QWindow::windowStateChanged, maskTimer, restart);
        // маску включаем после того, как углы доедут: иначе она обрежет их сразу
        connect(bridge.get(), &Bridge::viewChanged, maskTimer, [this] {
            if (maskTimer && window) maskTimer->start(window->mask().isEmpty() ? 420 : 60);
        });

        if (startVisible) {
            if (maximized) window->showMaximized();
            else window->show();
        } else if (maximized) {
            window->setWindowStates(Qt::WindowMaximized);
        }
        updateFrame();
        nativeFrame = bridge->featureSet.get("snap") && effects::enableNativeFrame(window, graphics.backend);
        applyMask();
        return true;
    }

    void unload() {
        if (bridge->picker) finishPick({}, "window_closed", {});
        quitting = true;
        engine.reset();                      // QML раньше моста
        window = nullptr;
        bridge->window = nullptr;
        maskTimer = nullptr;
        ui::releaseShownWidgets();
    }
};

App::App(int& argc, char** argv, AppOptions options) : d(std::make_unique<Private>()) {
    d->options = std::move(options);
    AppOptions& o = d->options;
    if (o.appId.isEmpty()) o.appId = defaultAppId(o.title);
    if (QCoreApplication::instance())
        qWarning("uni::App: an application object already exists, the gfx choice may be ignored");
    d->graphics = gfx::configure(o.gfx);
#ifdef Q_OS_WIN
    SetCurrentProcessExplicitAppUserModelID(reinterpret_cast<const wchar_t*>(o.appId.utf16()));
#endif
    ensureApp(argc, argv);
    QApplication::setApplicationName(o.title);
    QGuiApplication::setDesktopFileName(o.appId);      // app_id окна на Wayland
    gfx::applyToQt(d->graphics);

    const QString folder = o.configDir.isEmpty() ? configDir(o.appId) : o.configDir;
    QDir().mkpath(folder);
    d->settings = std::make_unique<Settings>(folder + "/settings.json");
    if (o.singleInstance) d->instance = std::make_unique<SingleInstance>(o.appId, folder);

    d->bridge = std::make_unique<Bridge>();
    Bridge* bridge = d->bridge.get();
    bridge->info = {{"title", o.title}, {"subtitle", o.subtitle}, {"icon", o.icon}};
    const QVariantMap defaults = viewDefaults();
    for (auto it = defaults.begin(); it != defaults.end(); ++it)
        bridge->viewValues.insert(it.key(), d->settings->get("view", it.key(), it.value()));
    bridge->state = {{"header", ""}, {"status", ""}, {"cover", ""}, {"content", ""},
                     {"hintIcon", "image"}, {"hintTitle", ""}, {"hintText", ""},
                     {"bleed", ""}, {"settings", ""}};
    Private* p = d.get();
    bridge->onViewChanged = [p](const QString& key, const QVariant& value) {
        p->settings->set("view", key, value);
        for (const auto& callback : QList(p->viewCallbacks)) safeCall(callback, key, value);
    };
    for (auto it = o.features.begin(); it != o.features.end(); ++it)
        bridge->featureSet.set(it.key(), it.value().toBool());
    bridge->featureSet.setListener([p](const QString& name) { p->featureChanged(name); });
    bridge->widgetAnimations = o.widgetAnimations;
    bridge->pickerDone = [p](const QStringList& paths, const QString& reason, const QString& label) {
        p->finishPick(paths, reason, label);
    };
    bridge->hideToTray = [this, p] {
        // без значка на панели спрятанное окно было бы не вернуть
        if (!(p->closeToTray && p->tray && p->tray->shown())) return false;
        QTimer::singleShot(0, p, [this] { hideWindow(); });
        return true;
    };
}

App::~App() {
    d->unload();
    d->tray.reset();
}

WindowFeatures& App::features() { return d->bridge->featureSet; }
bool App::widgetAnimations() const { return d->bridge->widgetAnimations; }
void App::setWidgetAnimations(bool value) {
    d->bridge->widgetAnimations = value;
    Q_EMIT d->bridge->motionChanged();
}

Tray& App::tray(TrayOptions options, bool closeToTray, bool windowItems) {
    if (d->tray) return *d->tray;
    if (options.appId.isEmpty()) options.appId = d->options.appId;
    if (!options.onClick) options.onClick = [this] { toggleWindow(); };
    d->tray = std::make_unique<Tray>(d->options.title, options);
    d->closeToTray = closeToTray;
    if (windowItems) {
        Menu& menu = d->tray->menu();
        MenuItem* footer = menu.separator();
        MenuAction* show = menu.action("Показать окно", [this] { showWindow(); }, {.icon = "window", .isDefault = true});
        MenuAction* hide = menu.action("Скрыть окно", [this] { hideWindow(); }, {.icon = "minimize"});
        menu.action("Выход", [this] { quit(); }, {.icon = "power"});
        menu.setFooter(footer);                 // пункты пользователя встают выше
        const auto refresh = [this, show, hide] {
            show->setVisible(!windowVisible());
            hide->setVisible(windowVisible());
        };
        d->tray->onMenuOpen(refresh);
        refresh();
    }
    return *d->tray;
}

void App::setCloseToTray(bool value) { d->closeToTray = value; }
bool App::closeToTray() const { return d->closeToTray; }
bool App::windowVisible() const {
    const QString now = d->state();
    return now != "hidden" && now != "minimized";
}

void App::showWindow() {
    QQuickWindow* window = d->window;
    if (!window) return;
    const Qt::WindowStates states = window->windowStates();
    if (!window->isVisible()) {
        Q_EMIT d->bridge->showRequested();
        if (states & Qt::WindowMaximized) window->showMaximized();
        else if (states & Qt::WindowFullScreen) window->showFullScreen();
        else window->showNormal();
        d->applyMask();
    } else if (states & Qt::WindowMinimized) {
        window->setWindowStates(states & ~Qt::WindowMinimized);
    }
    window->raise();
    window->requestActivate();
}

void App::hideWindow() {
    if (!d->window || !d->window->isVisible()) return;
    cancelPicker();
    d->rememberGeometry();
    Q_EMIT d->bridge->hideRequested();
}

void App::toggleWindow() {
    if (windowVisible()) hideWindow();
    else showWindow();
}

void App::quit() {
    if (d->window && d->window->isVisible()) close();
    else QCoreApplication::quit();
}

Action* App::titleButton(const QString& icon, const QString& tooltip, std::function<void()> callback,
                         const QString& name) {
    auto* action = new Action(icon, tooltip, std::move(callback), d->bridge.get());
    d->bridge->top << action;
    if (!name.isEmpty()) d->actions.insert(name, action);
    Q_EMIT d->bridge->itemsChanged();
    return action;
}

Action* App::bottomButton(const QString& icon, const QString& tooltip, std::function<void()> callback, Zone zone,
                          const QString& name) {
    auto* action = new Action(icon, tooltip, std::move(callback), d->bridge.get());
    Bridge* b = d->bridge.get();
    (zone == Zone::Left ? b->left : zone == Zone::Center ? b->center : b->right) << action;
    if (!name.isEmpty()) d->actions.insert(name, action);
    Q_EMIT b->itemsChanged();
    return action;
}

Action* App::action(const QString& name) const { return d->actions.value(name, nullptr); }

void App::addSection(const QString& text) {
    d->bridge->items << new Item("section", text, false, d->bridge.get());
    Q_EMIT d->bridge->itemsChanged();
}

void App::addSwitch(const QString& key, const QString& text, bool fallback, std::function<void(bool)> onChange,
                    const QString& hint) {
    auto* item = new Item("switch", text, d->settings->get("user", key, fallback), d->bridge.get());
    item->hint = hint;
    item->onChange = [this, key, onChange](const QVariant& v) {
        d->settings->set("user", key, v.toBool());
        safeCall(onChange, v.toBool());
    };
    d->userItems.insert(key, item);
    d->bridge->items << item;
    Q_EMIT d->bridge->itemsChanged();
}

void App::addSlider(const QString& key, const QString& text, double fallback, double minimum, double maximum,
                    std::function<void(double)> onChange, double step, int decimals, const QString& hint) {
    const double value = std::max(minimum, std::min(maximum, d->settings->get("user", key, fallback).toDouble()));
    auto* item = new Item("slider", text, value, d->bridge.get());
    item->hint = hint;
    item->minimum = minimum;
    item->maximum = maximum;
    item->step = step;
    item->decimals = decimals;
    item->onChange = [this, key, onChange](const QVariant& v) {
        d->settings->set("user", key, v.toDouble());
        safeCall(onChange, v.toDouble());
    };
    d->userItems.insert(key, item);
    d->bridge->items << item;
    Q_EMIT d->bridge->itemsChanged();
}

void App::addButton(const QString& text, std::function<void()> callback) {
    auto* item = new Item("button", text, false, d->bridge.get());
    item->onChange = [callback](const QVariant&) { safeCall(callback); };
    d->bridge->items << item;
    Q_EMIT d->bridge->itemsChanged();
}

QVariant App::value(const QString& key) const {
    const Item* item = d->userItems.value(key, nullptr);
    return item ? item->value() : QVariant();
}

void App::setValue(const QString& key, const QVariant& value) {
    if (Item* item = d->userItems.value(key, nullptr)) {
        item->setValue(value);
        d->settings->set("user", key, value);
    }
}

void App::setContent(const QString& qmlFile, const QList<QPair<QString, QObject*>>& context, bool bleed) {
    if (!context.isEmpty() && d->window) throw std::runtime_error("context objects must be passed before run()");
    d->context += context;
    d->bridge->pageNode = nullptr;
    Q_EMIT d->bridge->pageChanged();
    d->bridge->setState({{"content", toUrl(qmlFile).toString()}, {"bleed", bleed ? "1" : ""}});
}

void App::setSettingsContent(const QString& qmlFile, int width, const QList<QPair<QString, QObject*>>& context,
                             bool replace) {
    if (!context.isEmpty() && d->window) throw std::runtime_error("context objects must be passed before run()");
    d->context += context;
    if (width > 0) d->bridge->info.insert("settingsWidth", width);
    d->bridge->info.insert("settingsReplace", replace);
    d->bridge->setState({{"settings", toUrl(qmlFile).toString()}});
}

QVariant App::view(const QString& key) const { return d->bridge->viewValues.value(key); }

void App::setView(const QString& key, const QVariant& value) {
    const QVariantMap defaults = viewDefaults();
    if (!defaults.contains(key)) return;
    // тип приводится к типу значения по умолчанию
    QVariant typed = value;
    if (!typed.convert(defaults.value(key).metaType()) || d->bridge->viewValues.value(key) == typed) return;
    d->bridge->viewValues.insert(key, typed);
    d->settings->set("view", key, typed);
    Q_EMIT d->bridge->viewChanged();
}

void App::onView(std::function<void(const QString&, const QVariant&)> callback) {
    d->viewCallbacks << std::move(callback);
}

void App::setStrings(const QVariantMap& strings) {
    d->bridge->strings = strings;
    Q_EMIT d->bridge->stringsChanged();
}

bool App::settingsOpen() const { return d->bridge->settingsOpen; }
void App::openSettings(bool open) { d->bridge->openSettings(open); }

void App::placeholder(const QString& title, const QString& text, const QString& icon) {
    d->bridge->setState({{"hintTitle", title}, {"hintText", text}, {"hintIcon", icon}});
}
void App::setHeader(const QString& text) { d->bridge->setState({{"header", text}}); }
void App::setStatus(const QString& color) { d->bridge->setState({{"status", color}}); }
void App::setCover(const QString& path) {
    d->bridge->setState({{"cover", path.isEmpty() ? QString() : toUrl(path).toString()}});
}

void App::setWidgets(const ui::WidgetPtr& root) {
    const ui::WidgetPtr keep = std::exchange(d->bridge->pageNode, root);
    if (root) d->bridge->setState({{"content", ""}});
    Q_EMIT d->bridge->pageChanged();
}

void App::dialog(const QString& title, const ui::WidgetPtr& body, std::function<void()> onAccept,
                 const QString& okText, const QString& cancelText) {
    const ui::WidgetPtr keep = std::exchange(d->bridge->dialogBody, body);
    d->bridge->dialogInfo = {{"title", title}, {"ok", okText}, {"cancel", cancelText}};
    d->bridge->dialogCallback = std::move(onAccept);
    Q_EMIT d->bridge->dialogRequested();
}

void App::toast(const QString& text, bool error) { Q_EMIT d->bridge->toast(text, error); }

void App::confirm(const QString& title, const QString& text, std::function<void()> onAccept, const QString& okText,
                  bool danger) {
    d->bridge->confirmCallback = std::move(onAccept);
    Q_EMIT d->bridge->confirmRequested(title, text, okText, danger);
}

void App::shortcut(const QString& keys, std::function<void()> callback) {
    d->bridge->shortcutCallbacks.append({keys, std::move(callback)});
    Q_EMIT d->bridge->itemsChanged();
}

void App::onDrop(std::function<void(const QStringList&)> callback) {
    d->bridge->dropCallback = std::move(callback);
    Q_EMIT d->bridge->itemsChanged();
}

void App::onOpen(std::function<void(const QStringList&)> callback) { d->openCallback = std::move(callback); }

void App::callSoon(std::function<void()> fn) {
    QMetaObject::invokeMethod(d.get(), [fn = std::move(fn)] { safeCall(fn); }, Qt::QueuedConnection);
}

void App::minimize() { d->bridge->minimizeWindow(); }
void App::toggleMaximize() { d->bridge->toggleMaximize(); }
void App::toggleFullscreen() { d->bridge->toggleFullScreen(); }
void App::close() {
    d->bridge->forceClose = true;
    d->bridge->closeWindow();
}

void App::setSize(int width, int height) {
    d->options.size = {width, height};
    if (!d->window) return;
    d->lockedSize = {width, height};
    d->releaseLimits();
    d->window->resize(width, height);
    d->applyLimits();
}

QString App::state() const { return d->state(); }
QRect App::geometry() const {
    return d->window ? d->window->geometry() : QRect(QPoint(0, 0), d->options.size);
}
void App::onState(std::function<void(const QString&)> callback) { d->stateCallbacks << std::move(callback); }
void App::onClose(std::function<bool()> callback) { d->bridge->closeGuard = std::move(callback); }
QVariantMap App::diagnostics() const { return d->diagnostics(); }
void App::onReady(std::function<void(const QVariantMap&)> callback) {
    if (d->firstFrame) safeCall(callback, d->diagnostics());
    else d->readyCallbacks << std::move(callback);
}

namespace {
PickHandle startPick(App& app, App::Private* d, const QString& mode, bool multiple, const QString& title,
                     PickCallback onResult, const PickOptions& options);
}

PickHandle App::pickFile(PickCallback onResult, PickOptions options) {
    return startPick(*this, d.get(), "files", false, "Открыть файл", std::move(onResult), options);
}
PickHandle App::pickFiles(PickCallback onResult, PickOptions options) {
    return startPick(*this, d.get(), "files", true, "Открыть файлы", std::move(onResult), options);
}
PickHandle App::pickFolder(PickCallback onResult, PickOptions options) {
    options.types.clear();
    return startPick(*this, d.get(), "folder", false, "Выбрать папку", std::move(onResult), options);
}
PickHandle App::pickSave(PickCallback onResult, PickOptions options) {
    return startPick(*this, d.get(), "save", false, "Сохранить как", std::move(onResult), options);
}
void App::cancelPicker() {
    if (d->bridge->picker) Q_EMIT d->bridge->pickCancel("programmatic");
}

namespace {
PickHandle startPick(App& app, App::Private* d, const QString& mode, bool multiple, const QString& title,
                     PickCallback onResult, const PickOptions& options) {
    if (!d->window) throw std::runtime_error("file dialogs need a running window: call them after run() started");
    app.showWindow();                             // окно могло быть спрятано в трей
    if (const PickHandle previous = std::exchange(d->bridge->picker, nullptr))
        previous->finish({{}, "replaced", {}});
    auto request = std::make_shared<PickRequest>(++d->pickCounter, mode);
    d->bridge->picker = request;
    if (onResult) request->then(std::move(onResult));
    const QString folder = options.folder.isEmpty()
                               ? d->settings->get("window", "dir_" + mode, QString()).toString() : options.folder;
    Q_EMIT d->bridge->pickRequested({{"id", request->id()}, {"mode", mode},
                                     {"title", options.title.isEmpty() ? title : options.title},
                                     {"filters", filtersFrom(options.types)}, {"multiple", multiple},
                                     {"confirm", options.confirm}, {"name", options.name}, {"folder", folder}});
    return request;
}
}  // namespace

bool App::screenshot(const QString& path) { return d->window && d->window->grabWindow().save(path); }

bool App::claimInstance(const QStringList& args) {
    if (!d->instance || d->claimed) return true;
    if (d->instance->acquire()) return d->claimed = true;
    d->forwarded = d->instance->send(args);
    if (!d->forwarded) qCritical("Another instance holds the lock but does not answer");
    return false;
}

int App::run(bool visible, const std::optional<QStringList>& arguments) {
    if (!visible && !d->tray) throw std::runtime_error("run(false) without tray() would leave no interface");
    d->startVisible = visible;
    QStringList args = arguments ? *arguments : launchArguments();
    for (QString& arg : args) {
        const QFileInfo info(arg);
        if (!arg.isEmpty() && info.exists()) arg = info.absoluteFilePath();
    }
    if (!claimInstance(args)) return d->forwarded ? 0 : 1;
    int code = 1;
    if (d->load()) {
        if (d->instance)
            d->instance->listen([this](const QStringList& received) {
                showWindow();
                if (!received.isEmpty()) safeCall(d->openCallback, received);
            });
        if (!args.isEmpty() && d->openCallback) callSoon([this, args] { safeCall(d->openCallback, args); });
        code = QApplication::exec();
    }
    d->unload();
    if (d->tray) d->tray->close();
    d->settings->save();
    if (d->instance) d->instance->release();
    if (d->relaunch) {
        qputenv(gfx::kAttemptEnv, QByteArray::number(d->relaunch));
        if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), QCoreApplication::arguments().mid(1)))
            qCritical("Could not relaunch with the next renderer");
    }
    return code;
}

}  // namespace uni
