#include <QApplication>
#include <QCursor>
#include <QElapsedTimer>
#include <QEvent>
#include <QMenu>
#include <QTimer>
#include <QPainter>
#include <QPen>
#include <algorithm>
#include <csignal>

#include "uniwindow/settings.h"
#include "uniwindow/tray.h"

#ifdef Q_OS_WIN
#include <shobjidl.h>
#endif

namespace uni {

namespace {
volatile std::sig_atomic_t g_interrupted = 0;
void onInterrupt(int) { g_interrupted = 1; }

// Wayland не даёт открыть всплывающее окно без родителя, получившего ввод, а щелчок
// по значку приходит от панели по D-Bus. Поэтому меню показывается обычным окном без
// рамки: место выбирает композитор, виджеты (карточка, ползунки) работают как в меню.
// Окно закрывается выбором пункта, Esc или уходом фокуса.
class MenuWindowCloser : public QObject {
public:
    explicit MenuWindowCloser(QMenu* menu) : QObject(menu), flags_(menu->windowFlags()) {}

    bool eventFilter(QObject* object, QEvent* event) override {
        auto* menu = static_cast<QMenu*>(object);
        if (event->type() == QEvent::WindowDeactivate) {
            // подменю забирает фокус - это не уход из меню
            QTimer::singleShot(0, menu, [menu] {
                if (!menu->isActiveWindow() && !QApplication::activePopupWidget()) menu->hide();
            });
        } else if (event->type() == QEvent::Hide) {
            menu->removeEventFilter(this);
            const Qt::WindowFlags flags = flags_;
            QTimer::singleShot(0, menu, [menu, flags] {   // флаги меняются после скрытия
                if (!menu->isVisible()) menu->setWindowFlags(flags);
            });
            deleteLater();
        }
        return false;
    }

private:
    Qt::WindowFlags flags_;
};

void showMenuAsWindow(QMenu* menu) {
    // некоторые панели (waybar) шлют Activate дважды на один щелчок
    static QElapsedTimer lastCall;
    if (lastCall.isValid() && lastCall.elapsed() < 250) return;
    lastCall.start();
    if (menu->isVisible()) {                                 // повторный щелчок закрывает
        menu->hide();
        return;
    }
    auto* closer = new MenuWindowCloser(menu);
    menu->setAttribute(Qt::WA_TranslucentBackground);        // скруглённые углы без подложки
    menu->setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    Q_EMIT menu->aboutToShow();                              // show() этот сигнал не шлёт
    menu->installEventFilter(closer);
    // обычное окно само не закрывается выбором пункта, в отличие от всплывающего
    QObject::connect(menu, &QMenu::triggered, closer, [menu] { menu->hide(); });
    menu->adjustSize();
    menu->show();
    menu->activateWindow();
}
}  // namespace

Tray::Tray(const QString& title, TrayOptions options)
    : onClick(options.onClick), onDoubleClick(options.onDoubleClick), onMiddleClick(options.onMiddleClick),
      title_(title), visible_(options.visible) {
    if (!qobject_cast<QApplication*>(QCoreApplication::instance()))
        qFatal("uni::Tray: create the application first (uni::ensureApp or uni::App)");
    const QString appId = options.appId.isEmpty() ? defaultAppId(title) : options.appId;
#ifdef Q_OS_WIN
    SetCurrentProcessExplicitAppUserModelID(reinterpret_cast<const wchar_t*>(appId.utf16()));
#endif
    if (options.singleInstance) {
        instance_ = std::make_unique<SingleInstance>(appId + QStringLiteral("-tray"), configDir(appId));
        alreadyRunning_ = !instance_->acquire();
    }
    icon_ = std::make_unique<QSystemTrayIcon>();
    menu_ = std::make_unique<Menu>();
    connect(menu_->qmenu(), &QMenu::aboutToShow, this, [this] {
        for (const auto& callback : QList<std::function<void()>>(menuCallbacks_)) safeCall(callback);
    });
    icon_->setContextMenu(menu_->qmenu());
    connect(icon_.get(), &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) { activated(reason); });
    connect(icon_.get(), &QSystemTrayIcon::messageClicked, this, [this] { safeCall(messageCallback_); });
    clickTimer_.setSingleShot(true);
    connect(&clickTimer_, &QTimer::timeout, this, [this] { run(onClick); });
    connect(&animation_, &QTimer::timeout, this, [this] {
        if (!frames_.isEmpty()) paint(&frames_.at(frame_++ % frames_.size()));
    });
    setIcon(options.icon);
    setTooltip(options.tooltip.isEmpty() ? title : options.tooltip);
    if (visible_ && !alreadyRunning_) showIcon();
}

Tray::~Tray() { close(); }

void Tray::setIcon(const IconSource& icon) {
    base_ = icon.isEmpty() ? QIcon(glyphs::tile(QString(), title_)) : icon.icon(glyphs::text, true);
    paint();
}

void Tray::setBadge(int count) { setBadge(count > 0 ? QString::number(count) : QString()); }
void Tray::setBadge(const QString& text) {
    badge_ = text;
    badgeDot_ = false;
    paint();
}
void Tray::setBadgeDot() {
    badge_.clear();
    badgeDot_ = true;
    paint();
}
void Tray::clearBadge() { setBadge(QString()); }

void Tray::setProgress(std::optional<double> value) {
    progress_ = value ? std::optional<double>(std::clamp(*value, 0.0, 1.0)) : std::nullopt;
    paint();
}

void Tray::paint(const QIcon* frame) {
    const QIcon& base = frame ? *frame : base_;
    const bool badge = badgeDot_ || !badge_.isEmpty();
    if (!badge && !progress_) {
        icon_->setIcon(base);
        return;
    }
    QPixmap pixmap(64, 64);
    pixmap.fill(Qt::transparent);
    {
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        base.paint(&p, 0, 0, 64, 64);
        if (progress_) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x2B, 0x34, 0x45));
            p.drawRoundedRect(QRectF(2, 50, 60, 12), 6, 6);
            if (*progress_ > 0) {
                p.setBrush(glyphs::accent);
                p.drawRoundedRect(QRectF(2, 50, std::max(12.0, 60 * *progress_), 12), 6, 6);
            }
        }
        if (badge) {
            const QRectF rect = badgeDot_ ? QRectF(38, 0, 26, 26) : QRectF(24, 0, 40, 40);
            p.setPen(QPen(glyphs::tileColor, 3));
            p.setBrush(glyphs::danger);
            p.drawEllipse(rect);
            if (!badgeDot_) {
                bool number = false;
                const int count = badge_.toInt(&number);
                const QString text = number && count > 99 ? QStringLiteral("99+") : badge_.left(3);
                QFont font = p.font();
                font.setPixelSize(text.size() < 2 ? 30 : (text.size() == 2 ? 24 : 18));
                font.setBold(true);
                p.setFont(font);
                p.setPen(Qt::white);
                p.drawText(rect, Qt::AlignCenter, text);
            }
        }
    }
    icon_->setIcon(QIcon(pixmap));
}

void Tray::animate(const QList<IconSource>& frames, int interval) {
    stopAnimation();
    for (const IconSource& frame : frames) frames_ << frame.icon(glyphs::text, true);
    if (frames_.isEmpty()) return;
    frame_ = 0;
    animation_.start(interval);
    paint(&frames_.at(frame_++));
}

void Tray::blink(int interval) {
    QPixmap empty(64, 64);
    empty.fill(Qt::transparent);
    animate({IconSource(base_), IconSource(QIcon(empty))}, interval);
}

void Tray::stopAnimation() {
    const bool was = animation_.isActive();
    animation_.stop();
    frames_.clear();
    if (was) paint();
}

QString Tray::tooltip() const { return icon_->toolTip(); }
void Tray::setTooltip(const QString& value) { icon_->setToolTip(value); }

void Tray::setVisible(bool value) {
    visible_ = value;
    if (value) showIcon();
    else icon_->hide();
}

bool Tray::shown() const { return icon_->isVisible() && QSystemTrayIcon::isSystemTrayAvailable(); }

void Tray::showIcon() {
    if (!visible_) return;
    icon_->show();
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        // при автозапуске панель может появиться позже программы
        qWarning("System tray is not available yet");
        QTimer::singleShot(2000, this, [this] { retry(); });
    }
}

void Tray::retry() {
    if (!visible_ || alreadyRunning_) return;
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        icon_->hide();
        icon_->show();
    } else {
        QTimer::singleShot(2000, this, [this] { retry(); });
    }
}

void Tray::openMenu() {
    QMenu* menu = menu_->qmenu();
    if (QGuiApplication::platformName().startsWith(QLatin1String("wayland"))) {
        showMenuAsWindow(menu);
        return;
    }
    menu->popup(QCursor::pos());
    menu->activateWindow();
}

void Tray::run(const ClickHandler& handler) {
    if (handler.menu) openMenu();
    else safeCall(handler.callback);
}

void Tray::activated(QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::Trigger) {
        if (skipTrigger_) skipTrigger_ = false;              // второй щелчок двойного (Windows)
        else if (!onDoubleClick) run(onClick);
        else clickTimer_.start(QApplication::doubleClickInterval());   // вдруг щелчок двойной
    } else if (reason == QSystemTrayIcon::DoubleClick) {
        if (onDoubleClick) {
            clickTimer_.stop();
#ifdef Q_OS_WIN
            skipTrigger_ = true;
#endif
            run(onDoubleClick);
        }
    } else if (reason == QSystemTrayIcon::MiddleClick) {
        run(onMiddleClick);
    }
}

void Tray::notify(const QString& title, const QString& text, const IconSource& icon, int timeoutMs,
                  std::function<void()> onClickMessage) {
    messageCallback_ = std::move(onClickMessage);
    if (icon.isEmpty()) {
        icon_->showMessage(title, text, icon_->icon(), timeoutMs);
        return;
    }
    const std::pair<const char*, QSystemTrayIcon::MessageIcon> standard[] = {
        {"info", QSystemTrayIcon::Information}, {"warning", QSystemTrayIcon::Warning},
        {"error", QSystemTrayIcon::Critical}};
    for (const auto& [name, kind] : standard) {
        if (icon.sameAs(IconSource(name))) {
            icon_->showMessage(title, text, kind, timeoutMs);
            return;
        }
    }
    icon_->showMessage(title, text, icon.icon(glyphs::text, true), timeoutMs);
}

void Tray::callSoon(std::function<void()> fn) {
    QMetaObject::invokeMethod(this, [fn = std::move(fn)] { safeCall(fn); }, Qt::QueuedConnection);
}

int Tray::run() {
    if (alreadyRunning_) {
        return instance_->send(launchArguments()) ? 0 : 1;
    }
    QApplication::setQuitOnLastWindowClosed(false);
    if (instance_) instance_->listen([this](const QStringList& args) { safeCall(onOpen, args); });
    g_interrupted = 0;
    auto previous = std::signal(SIGINT, onInterrupt);
    QTimer watch;
    connect(&watch, &QTimer::timeout, this, [this] {
        if (g_interrupted) quit();
    });
    watch.start(200);
    const int code = QApplication::exec();
    std::signal(SIGINT, previous);
    close();
    return code;
}

void Tray::close() {
    stopAnimation();
    visible_ = false;
    if (icon_) icon_->hide();
    if (instance_ && !alreadyRunning_) instance_->release();
}

void Tray::quit() { QApplication::quit(); }

}  // namespace uni
