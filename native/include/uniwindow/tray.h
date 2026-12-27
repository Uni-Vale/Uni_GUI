#pragma once
// Значок в трее и меню в стиле UNI. Окно для этого не нужно.
//
//   uni::ensureApp(argc, argv);
//   uni::Tray tray("Мой инструмент", {.icon = "play", .onClick = uni::openMenu});
//   tray.menu().action("Выход", [&] { tray.quit(); }, {.icon = "power"});
//   return tray.run();
//
// Пункты меню принадлежат меню: указатели действительны до remove()/clear().
#include <QAction>
#include <QLabel>
#include <QList>
#include <QMenu>
#include <QPointer>
#include <QProgressBar>
#include <QSlider>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QToolButton>
#include <QWidgetAction>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>

#include "common.h"
#include "glyphs.h"
#include "instance.h"

namespace uni {

class Menu;

// ------------------------------------------------------------------ пункты меню
class MenuItem : public QObject {
    Q_OBJECT
public:
    MenuItem(Menu* menu, QList<QAction*> actions);
    virtual QString text() const;
    virtual void setText(const QString& value);
    bool enabled() const;
    void setEnabled(bool value);
    bool visible() const { return visible_; }
    void setVisible(bool value);
    void remove();
    QAction* qaction() const { return actions_.value(0); }

protected:
    friend class Menu;
    Menu* menu_;
    QList<QAction*> actions_;
    bool visible_ = true;
};

class MenuAction : public MenuItem {
    Q_OBJECT
public:
    MenuAction(Menu* menu, QAction* action, std::function<void()> callback, const IconSource& icon);
    void setIcon(const IconSource& icon);
    virtual void trigger();
    std::function<void()> callback;
};

// Пункт с галочкой; меню после щелчка остаётся открытым.
class MenuToggle : public MenuItem {
    Q_OBJECT
public:
    MenuToggle(Menu* menu, QAction* action, bool value, std::function<void(bool)> onChange);
    bool value() const { return value_; }
    void setValue(bool value);
    void trigger();
    std::function<void(bool)> onChange;

private:
    bool value_;
};

// Один выбранный вариант из нескольких; value - его номер.
class MenuRadio : public MenuItem {
    Q_OBJECT
public:
    MenuRadio(Menu* menu, QList<QAction*> actions, int value, std::function<void(int)> onChange);
    int value() const { return value_; }
    void setValue(int value);
    void choose(int index);
    std::function<void(int)> onChange;

private:
    int value_ = 0;
};

class Submenu : public MenuItem {
    Q_OBJECT
public:
    Submenu(Menu* menu, Menu* child);
    Menu* menu() const { return child_; }
    Menu* operator->() const { return child_; }

private:
    Menu* child_;
};

class MenuHeader : public MenuItem {
    Q_OBJECT
public:
    MenuHeader(Menu* menu, QWidgetAction* action, QLabel* label);
    QString text() const override;
    void setText(const QString& value) override;

private:
    QLabel* label_;
};

struct SliderOptions {
    double step = 0.01;
    int decimals = 2;
    QString suffix;
    MenuItem* before = nullptr;
};

class MenuSlider : public MenuItem {
    Q_OBJECT
public:
    MenuSlider(Menu* menu, QWidgetAction* action, const QString& text, double value, double minimum,
               double maximum, const SliderOptions& options, std::function<void(double)> onChange);
    QString text() const override;
    void setText(const QString& value) override;
    double value() const;
    void setValue(double value);
    std::function<void(double)> onChange;

private:
    void show();
    double minimum_, step_;
    int decimals_;
    QString suffix_;
    QLabel* label_;
    QLabel* number_;
    QSlider* bar_;
};

// value 0..1; std::nullopt - неизвестная длительность.
class MenuProgress : public MenuItem {
    Q_OBJECT
public:
    MenuProgress(Menu* menu, QWidgetAction* action, const QString& text, std::optional<double> value);
    QString text() const override;
    void setText(const QString& value) override;
    std::optional<double> value() const;
    void setValue(std::optional<double> value);

private:
    QLabel* label_;
    QProgressBar* bar_;
};

struct ButtonSpec {
    IconSource icon;
    std::function<void()> callback;
    QString tooltip;
};

class MenuButtonRow : public MenuItem {
    Q_OBJECT
public:
    MenuButtonRow(Menu* menu, QWidgetAction* action, const QList<ButtonSpec>& specs);
    void setButtonIcon(int index, const IconSource& icon);
    const QList<QToolButton*>& buttons() const { return buttons_; }

private:
    QList<QToolButton*> buttons_;
};

struct CardOptions {
    QString caption;
    IconSource cover;                 // путь, байты, data:-URL или QPixmap
    QList<ButtonSpec> buttons;
    MenuItem* before = nullptr;
};

struct CardUpdate {                   // незаданные поля не меняются
    std::optional<QString> title, subtitle, caption;
    std::optional<IconSource> cover;
};

// Карточка: обложка, подписи и кнопки (как медиа-карточка плеера).
class MenuCard : public MenuItem {
    Q_OBJECT
public:
    MenuCard(Menu* menu, QWidgetAction* action, const QString& title, const QString& subtitle,
             const CardOptions& options);
    void update(const CardUpdate& values);
    void setButtonIcon(int index, const IconSource& icon);
    QString text() const override;
    void setText(const QString& value) override;

private:
    void paint();
    QLabel* caption_;
    QLabel* title_;
    QLabel* subtitle_;
    QLabel* cover_;
    IconSource coverSource_;
    QList<QToolButton*> buttons_;
};

class MenuWidget : public MenuItem {
    Q_OBJECT
public:
    MenuWidget(Menu* menu, QWidgetAction* action, QWidget* widget);
    QWidget* widget() const { return widget_; }

private:
    QWidget* widget_;
};

// ------------------------------------------------------------------------- меню
struct ActionOptions {
    IconSource icon;
    bool enabled = true;
    bool isDefault = false;           // выделить жирным
    QString shortcut;                 // только подпись справа
    MenuItem* before = nullptr;
};

class Menu : public QObject {
    Q_OBJECT
public:
    explicit Menu(QWidget* parentWidget = nullptr, QObject* parent = nullptr);
    ~Menu() override;

    MenuAction* action(const QString& text, std::function<void()> callback = {}, const ActionOptions& options = {});
    MenuToggle* toggle(const QString& text, bool value = false, std::function<void(bool)> onChange = {},
                       MenuItem* before = nullptr);
    MenuRadio* radio(const QStringList& options, int value = 0, std::function<void(int)> onChange = {},
                     MenuItem* before = nullptr);
    Submenu* submenu(const QString& text, const IconSource& icon = {}, MenuItem* before = nullptr);
    MenuItem* separator(MenuItem* before = nullptr);
    MenuHeader* header(const QString& text, MenuItem* before = nullptr);
    MenuSlider* slider(const QString& text, double value, double minimum, double maximum,
                       std::function<void(double)> onChange = {}, const SliderOptions& options = {});
    MenuProgress* progress(const QString& text = {}, std::optional<double> value = 0.0, MenuItem* before = nullptr);
    MenuButtonRow* buttons(const QList<ButtonSpec>& specs, MenuItem* before = nullptr);
    MenuCard* card(const QString& title = {}, const QString& subtitle = {}, const CardOptions& options = {});
    MenuWidget* widget(QWidget* widget, MenuItem* before = nullptr);

    void clear();
    const QList<MenuItem*>& items() const { return items_; }
    QMenu* qmenu() const { return qmenu_; }
    void setFooter(MenuItem* footer) { footer_ = footer; }   // новые пункты встают перед ним

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    friend class MenuItem;
    template <class T> T* insert(T* item, MenuItem* before);
    void drop(MenuItem* item);
    QPointer<QMenu> qmenu_;
    bool ownsMenu_ = false;
    QList<MenuItem*> items_;
    MenuItem* footer_ = nullptr;
};

// ------------------------------------------------------------------------- трей
struct OpenMenu {};
inline constexpr OpenMenu openMenu{};

// Что делать по щелчку: ничего, функция или uni::openMenu.
struct ClickHandler {
    ClickHandler() = default;
    ClickHandler(OpenMenu) : menu(true) {}
    template <class F>
        requires std::is_invocable_v<F&>
    ClickHandler(F f) : callback(std::move(f)) {}
    explicit operator bool() const { return menu || static_cast<bool>(callback); }
    std::function<void()> callback;
    bool menu = false;
};

struct TrayOptions {
    IconSource icon;                  // пусто - плитка с буквой названия
    QString tooltip;
    QString appId;
    ClickHandler onClick, onDoubleClick, onMiddleClick;
    bool visible = true;
    bool singleInstance = false;
};

class Tray : public QObject {
    Q_OBJECT
public:
    explicit Tray(const QString& title, TrayOptions options = {});
    ~Tray() override;

    static bool available() { return QSystemTrayIcon::isSystemTrayAvailable(); }
    Menu& menu() { return *menu_; }
    QSystemTrayIcon& qicon() { return *icon_; }

    void setIcon(const IconSource& icon);
    void setBadge(int count);                 // 0 - убрать
    void setBadge(const QString& text);       // пусто - убрать
    void setBadgeDot();
    void clearBadge();
    std::optional<double> progress() const { return progress_; }
    void setProgress(std::optional<double> value);
    void animate(const QList<IconSource>& frames, int interval = 150);
    void blink(int interval = 500);
    void stopAnimation();

    QString tooltip() const;
    void setTooltip(const QString& value);
    void setVisible(bool value);
    void show() { setVisible(true); }
    void hide() { setVisible(false); }
    bool shown() const;                       // значок действительно есть на панели
    bool alreadyRunning() const { return alreadyRunning_; }

    void onMenuOpen(std::function<void()> callback) { menuCallbacks_.append(std::move(callback)); }
    void openMenu();
    // icon: "info", "warning", "error", имя значка или файл; пусто - значок трея.
    void notify(const QString& title, const QString& text = {}, const IconSource& icon = {},
                int timeoutMs = 5000, std::function<void()> onClick = {});

    void callSoon(std::function<void()> fn);  // из любого потока
    int run();                                // цикл событий без окна
    void close();
    void quit();

    ClickHandler onClick, onDoubleClick, onMiddleClick;
    std::function<void(const QStringList&)> onOpen;   // аргументы второго запуска

private:
    void paint(const QIcon* frame = nullptr);
    void showIcon();
    void retry();
    void run(const ClickHandler& handler);
    void activated(QSystemTrayIcon::ActivationReason reason);

    QString title_;
    std::unique_ptr<SingleInstance> instance_;
    bool alreadyRunning_ = false;
    std::unique_ptr<QSystemTrayIcon> icon_;
    std::unique_ptr<Menu> menu_;
    QList<std::function<void()>> menuCallbacks_;
    std::function<void()> messageCallback_;
    bool visible_ = true;
    bool badgeDot_ = false;
    QString badge_;
    std::optional<double> progress_;
    QIcon base_;
    QList<QIcon> frames_;
    int frame_ = 0;
    QTimer animation_;
    QTimer clickTimer_;
    bool skipTrigger_ = false;
};

}  // namespace uni
