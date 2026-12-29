#pragma once
// uni::App - окно в стиле UNI одним объектом.
//
// Порядок: создать -> добавить кнопки/настройки/обработчики -> run().
// Все методы вызываются из GUI-потока; из других потоков - через callSoon().
#include <QList>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>
#include <functional>
#include <memory>
#include <optional>

#include "features.h"
#include "files.h"
#include "tray.h"
#include "ui.h"

namespace uni {

// Кнопка верхней или нижней панели. Свойства можно менять во время работы.
class Action : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString icon READ icon WRITE setIcon NOTIFY changed)
    Q_PROPERTY(QString tooltip READ tooltip WRITE setTooltip NOTIFY changed)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY changed)
public:
    Action(const QString& icon, const QString& tooltip, std::function<void()> callback, QObject* parent = nullptr)
        : QObject(parent), icon_(icon), tooltip_(tooltip), callback_(std::move(callback)) {}
    QString icon() const { return icon_; }
    QString tooltip() const { return tooltip_; }
    bool enabled() const { return enabled_; }
    bool active() const { return active_; }
    void setIcon(const QString& v) { change(icon_, v); }
    void setTooltip(const QString& v) { change(tooltip_, v); }
    void setEnabled(bool v) { change(enabled_, v); }
    void setActive(bool v) { change(active_, v); }
public Q_SLOTS:
    void trigger() { safeCall(callback_); }
Q_SIGNALS:
    void changed();
private:
    template <class T> void change(T& field, const T& value) {
        if (field == value) return;
        field = value;
        Q_EMIT changed();
    }
    QString icon_, tooltip_;
    bool enabled_ = true, active_ = false;
    std::function<void()> callback_;
};

enum class Zone { Left, Center, Right };

struct AppOptions {
    QString title;
    QString appId;                       // пусто - из названия
    QString subtitle;
    QString icon = QStringLiteral("image");
    QSize size{1000, 680};
    QSize minSize{640, 420};
    QString gfx = QStringLiteral("auto");   // auto, d3d11, d3d12, opengl, vulkan, software
    bool singleInstance = false;
    QVariantMap features;                // {{"maximizable", false}}
    bool widgetAnimations = true;
    QString configDir;                   // пусто - папка по appId
};

struct PickOptions {
    QString title;                       // пусто - подходящий по режиму
    QList<FileFilter> types;             // пусто - любые
    QString folder;                      // пусто - последняя использованная
    QString confirm;                     // подпись кнопки
    QString name;                        // предлагаемое имя (pickSave)
};

using PickCallback = std::function<void(const PickResult&)>;

class App {
public:
    // argc должен жить дольше App (передавайте аргументы main как есть).
    App(int& argc, char** argv, AppOptions options);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    WindowFeatures& features();
    bool widgetAnimations() const;
    void setWidgetAnimations(bool value);

    // -- трей и скрытие окна
    // closeToTray: кнопка закрытия прячет окно. windowItems: «Показать/Скрыть окно» и «Выход».
    // Повторный вызов возвращает уже созданный значок.
    Tray& tray(TrayOptions options = {}, bool closeToTray = true, bool windowItems = true);
    void setCloseToTray(bool value);
    bool closeToTray() const;
    bool windowVisible() const;
    void showWindow();
    void hideWindow();
    void toggleWindow();
    void quit();                                       // closeToTray и onClose не мешают

    // -- кнопки
    Action* titleButton(const QString& icon, const QString& tooltip, std::function<void()> callback = {},
                        const QString& name = {});
    Action* bottomButton(const QString& icon, const QString& tooltip, std::function<void()> callback = {},
                         Zone zone = Zone::Left, const QString& name = {});
    Action* action(const QString& name) const;          // nullptr, если нет

    // -- панель настроек (значения сохраняются сами)
    void addSection(const QString& text);
    void addSwitch(const QString& key, const QString& text, bool fallback = false,
                   std::function<void(bool)> onChange = {}, const QString& hint = {});
    void addSlider(const QString& key, const QString& text, double fallback, double minimum = 0.0,
                   double maximum = 1.0, std::function<void(double)> onChange = {}, double step = 0.01,
                   int decimals = 2, const QString& hint = {});
    void addButton(const QString& text, std::function<void()> callback);
    QVariant value(const QString& key) const;
    void setValue(const QString& key, const QVariant& value);

    // -- содержимое
    // Своя QML-страница (путь или qrc:/...). context - объекты, видимые из QML; только до run().
    // bleed: без боковых и нижнего полей - у страницы своя разметка.
    void setContent(const QString& qmlFile, const QList<QPair<QString, QObject*>>& context = {}, bool bleed = false);
    // свой блок в панели настроек; width - ширина панели (0 - обычная).
    void setSettingsContent(const QString& qmlFile, int width = 0,
                            const QList<QPair<QString, QObject*>>& context = {}, bool replace = false);

    // -- вид окна и строки оболочки
    QVariant view(const QString& key) const;            // ui_style, glass, glass_opacity, aero_* ...
    void setView(const QString& key, const QVariant& value);   // из кода; onView не вызывается
    void onView(std::function<void(const QString&, const QVariant&)> callback);
    void setStrings(const QVariantMap& strings);        // перевод и свои подписи
    bool settingsOpen() const;
    void openSettings(bool open = true);
    void placeholder(const QString& title, const QString& text = {}, const QString& icon = QStringLiteral("image"));
    void setHeader(const QString& text);
    void setStatus(const QString& color);
    void setCover(const QString& path);                 // пусто - убрать
    void setWidgets(const ui::WidgetPtr& root);         // nullptr - убрать
    void dialog(const QString& title, const ui::WidgetPtr& body, std::function<void()> onAccept = {},
                const QString& okText = QStringLiteral("OK"), const QString& cancelText = QStringLiteral("Отмена"));

    // -- диалоги и события
    void toast(const QString& text, bool error = false);
    void confirm(const QString& title, const QString& text, std::function<void()> onAccept,
                 const QString& okText = QStringLiteral("OK"), bool danger = false);
    void shortcut(const QString& keys, std::function<void()> callback);
    void onDrop(std::function<void(const QStringList&)> callback);
    void onOpen(std::function<void(const QStringList&)> callback);
    void callSoon(std::function<void()> fn);            // из любого потока

    // -- окно
    void minimize();
    void toggleMaximize();
    void toggleFullscreen();
    void close();                                       // closable и onClose не мешают
    void setSize(int width, int height);
    QString state() const;                              // hidden|normal|minimized|maximized|fullscreen
    QRect geometry() const;
    void onState(std::function<void(const QString&)> callback);
    void onClose(std::function<bool()> callback);       // false - отменить закрытие

    // -- диагностика
    QVariantMap diagnostics() const;
    void onReady(std::function<void(const QVariantMap&)> callback);   // после первого кадра

    // -- выбор файлов (после запуска run())
    PickHandle pickFile(PickCallback onResult = {}, PickOptions options = {});
    PickHandle pickFiles(PickCallback onResult = {}, PickOptions options = {});
    PickHandle pickFolder(PickCallback onResult = {}, PickOptions options = {});
    PickHandle pickSave(PickCallback onResult = {}, PickOptions options = {});   // только путь
    void cancelPicker();

    bool screenshot(const QString& path);
    // singleInstance: занять место первого экземпляра до run(); false - args переданы
    // уже работающей программе.
    bool claimInstance(const QStringList& args);
    // visible=false - спрятанным, вместе с tray(). arguments - пути для onOpen
    // (по умолчанию вся командная строка).
    int run(bool visible = true, const std::optional<QStringList>& arguments = std::nullopt);

    struct Private;

private:
    std::unique_ptr<Private> d;
};

}  // namespace uni
