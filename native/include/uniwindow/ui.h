#pragma once
// Виджеты UNI на C++.
//
// Виджет - объект со свойствами; они меняются на лету: label->setText("..."),
// widget->set("name", value). Контейнеры принимают детей списком и методами add/remove/clear.
// Менять виджеты можно только из GUI-потока (из других - app.callSoon).
//
// Цвета задаются именем темы: accent, accent_soft, blue, danger, success, text,
// text2, muted, surface, raised, track, border, glass, none - или "#RRGGBB".
//
// Виджеты живут в shared_ptr. Обработчик, захвативший Ref на собственный контейнер,
// образует цикл и не даст памяти освободиться - захватывайте указатель или std::weak_ptr.
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariant>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace uni::ui {

class Widget;
using WidgetPtr = std::shared_ptr<Widget>;
using Widgets = std::vector<WidgetPtr>;

namespace detail {
template <class R>
std::function<void(const QVariant&)> wrap(std::function<R()> fn) {
    return [fn](const QVariant&) { fn(); };
}
template <class R, class A>
std::function<void(const QVariant&)> wrap(std::function<R(A)> fn) {
    return [fn](const QVariant& value) {
        if constexpr (std::is_same_v<std::decay_t<A>, QVariant>) fn(value);
        else fn(value.template value<std::decay_t<A>>());
    };
}
}  // namespace detail

// shared_ptr с цепочкой настройки: ui::button("Ок", fn).with("variant", "primary").
template <class T>
class Ref : public std::shared_ptr<T> {
public:
    Ref() = default;
    Ref(std::shared_ptr<T> ptr) : std::shared_ptr<T>(std::move(ptr)) {}
    Ref& with(const QString& name, const QVariant& value) {
        this->get()->set(name, value);
        return *this;
    }
    // Тип аргумента берётся из лямбды: bool, int, double, QString, QVariant или без аргумента.
    template <class F>
    Ref& onChange(F fn) {
        this->get()->setOnChange(detail::wrap(std::function(std::move(fn))));
        return *this;
    }
    Ref& onClick(std::function<void()> fn) {
        this->get()->setOnClick(std::move(fn));
        return *this;
    }
};

template <class T, class... A>
Ref<T> make(A&&... args) {
    return Ref<T>(std::make_shared<T>(std::forward<A>(args)...));
}

// Базовый класс. Общие свойства: visible, enabled, tooltip, stretch, width, height, animate.
class Widget : public QObject, public std::enable_shared_from_this<Widget> {
    Q_OBJECT
    Q_PROPERTY(QVariantMap p READ props NOTIFY changed)
    Q_PROPERTY(QVariantList kids READ kidObjects NOTIFY kidsChanged)
    Q_PROPERTY(QString source READ source CONSTANT)

public:
    // qml - имя файла из qml/UniKit/widgets без расширения.
    explicit Widget(const QString& qml, Widgets kids = {}, const QVariantMap& props = {});
    ~Widget() override;

    QVariant get(const QString& name) const { return props_.value(name); }
    void set(const QString& name, const QVariant& value);
    void update(const QVariantMap& values);
    QVariantMap props() const { return props_; }

    bool visible() const { return get("visible").toBool(); }
    void setVisible(bool value) { set("visible", value); }
    bool isEnabled() const { return get("enabled").toBool(); }
    void setEnabled(bool value) { set("enabled", value); }
    QString text() const { return get("text").toString(); }
    void setText(const QString& value) { set("text", value); }
    QVariant value() const { return get("value"); }
    void setValue(const QVariant& value) { set("value", value); }   // on_change не вызывается

    void setOnChange(std::function<void(const QVariant&)> fn) { onChange_ = std::move(fn); }
    void setOnClick(std::function<void()> fn);

    virtual void add(const WidgetPtr& kid);
    void add(const Widgets& kids);
    virtual void insert(int index, const WidgetPtr& kid);
    virtual void remove(const Widget* kid);
    void remove(const WidgetPtr& kid) { remove(kid.get()); }
    virtual void clear();
    const Widgets& kids() const { return kids_; }

    virtual QString source() const;
    QVariantList kidObjects() const;

public Q_SLOTS:
    virtual void commit(const QVariant& value);        // значение изменил пользователь
    void retain();                                     // QML начал показывать виджет
    void release();
    void click();

Q_SIGNALS:
    void changed();
    void kidsChanged();

protected:
    QVariantMap props_;
    Widgets kids_;
    QString qml_;
    std::function<void(const QVariant&)> onChange_;
    std::function<void()> onClick_;
    QVariant coerce(const QVariant& value) const;
};

// Освобождает всё, что ещё держал QML. Вызывается приложением после разборки окна.
void releaseShownWidgets();

// ---------------------------------------------------------------- контейнеры --
class Column : public Widget {
public:
    explicit Column(Widgets kids = {}, int spacing = 10, int padding = 0)
        : Widget("Column", std::move(kids), {{"spacing", spacing}, {"padding", padding}}) {}
};
class Row : public Widget {
public:
    explicit Row(Widgets kids = {}, int spacing = 10, int padding = 0)
        : Widget("Row", std::move(kids), {{"spacing", spacing}, {"padding", padding}}) {}
};
class Grid : public Widget {
public:
    explicit Grid(Widgets kids = {}, int columns = 2, int spacing = 10)
        : Widget("Grid", std::move(kids), {{"columns", columns}, {"spacing", spacing}}) {}
};
class Card : public Widget {
public:
    explicit Card(Widgets kids = {}, const QString& title = {}, int spacing = 10)
        : Widget("Card", std::move(kids), {{"title", title}, {"spacing", spacing}}) {}
};
// Примитив для своих виджетов: прямоугольник с детьми, цветом и кликом.
// Свойства: color, border, radius, padding, spacing, horizontal, hover.
class Box : public Widget {
public:
    explicit Box(Widgets kids = {})
        : Widget("Box", std::move(kids), {{"color", "none"}, {"border", "none"}, {"radius", 10}, {"padding", 10},
                                          {"spacing", 6}, {"horizontal", false}, {"hover", ""}}) {}
};
class Scroll : public Widget {
public:
    explicit Scroll(Widgets kids = {}, int height = 200, int spacing = 8)
        : Widget("Scroll", std::move(kids), {{"height", height}, {"spacing", spacing}}) {}
};
using Page = std::pair<QString, WidgetPtr>;
class Tabs : public Widget {
public:
    explicit Tabs(const std::vector<Page>& pages, int value = 0);
};
class Expander : public Widget {
public:
    explicit Expander(const QString& title, Widgets kids = {}, bool value = false)
        : Widget("Expander", std::move(kids), {{"title", title}, {"value", value}}) {}
};
class Spacer : public Widget {
public:
    Spacer() : Widget("Spacer", {}, {{"stretch", true}}) {}
};
class Divider : public Widget {
public:
    Divider() : Widget("Divider") {}
};

inline const QStringList transitions = {"none", "fade", "slide", "slide_up", "cover", "zoom", "fold"};
inline const QStringList barStyles = {"pill", "line", "outline"};

struct PagesOptions {
    int value = 0;
    QString transition = QStringLiteral("fade");
    int duration = 260;
    QStringList icons;
};

// Видна одна страница, переключение с переходом. value - номер текущей страницы.
class Pages : public Widget {
public:
    explicit Pages(const std::vector<Page>& pages = {}, const PagesOptions& options = {});
    Widget* current() const;
    int indexOf(const QString& title) const;
    void show(int index);                    // отрицательный номер - с конца
    void show(const QString& title);
    void show(const Widget* page);
    void addPage(const QString& title, const WidgetPtr& page, const QString& icon = {},
                 std::optional<int> index = {});
    void removePage(int index);
    void add(const WidgetPtr& kid) override;
    void insert(int index, const WidgetPtr& kid) override;
    void remove(const Widget* kid) override;
    void clear() override;
    using Widget::add;
    using Widget::remove;

private:
    void apply(const QStringList& titles, const QStringList& icons, const Widget* current);
};

struct PageBarOptions {
    QString orientation = QStringLiteral("horizontal");   // horizontal | vertical
    QString style = QStringLiteral("pill");               // pill | line | outline
    bool animated = true;
    int value = 0;                                        // без Pages
    QStringList icons;                                    // без Pages
};

// Переключатель страниц: следит за Pages сам или работает отдельно.
class PageBar : public Widget {
public:
    explicit PageBar(const Ref<Pages>& pages, const PageBarOptions& options = {});
    explicit PageBar(const QStringList& titles, const PageBarOptions& options = {});
    void commit(const QVariant& value) override;

private:
    void follow();
    std::weak_ptr<Widget> pages_;
};

// ---------------------------------------------------------------- показ данных --
// style: body | title | heading | caption | mono
class Label : public Widget {
public:
    explicit Label(const QString& text = {}, const QString& style = QStringLiteral("body"))
        : Widget("Label", {}, {{"text", text}, {"style", style}, {"color", ""}, {"align", "left"}}) {}
};
class Icon : public Widget {
public:
    explicit Icon(const QString& name, int size = 20, const QString& color = QStringLiteral("text2"))
        : Widget("Icon", {}, {{"name", name}, {"size", size}, {"color", color}}) {}
};
class Badge : public Widget {
public:
    explicit Badge(const QString& text, const QString& color = QStringLiteral("accent"))
        : Widget("Badge", {}, {{"text", text}, {"color", color}}) {}
};
class Picture : public Widget {
public:
    explicit Picture(const QString& path = {}, int height = 160);
    void load(const QString& path);
};
// value 0..1; std::nullopt - неизвестная длительность.
class ProgressBar : public Widget {
public:
    explicit ProgressBar(std::optional<double> value = 0.0, const QString& color = QStringLiteral("accent"))
        : Widget("ProgressBar", {}, {{"value", value.value_or(-1.0)}, {"color", color}}) {}
};
class ProgressRing : public Widget {
public:
    explicit ProgressRing(double value = 0.0, int size = 72, const QString& color = QStringLiteral("accent"))
        : Widget("ProgressRing", {}, {{"value", value}, {"size", size}, {"color", color}}) {}
};
class Spinner : public Widget {
public:
    explicit Spinner(int size = 28) : Widget("Spinner", {}, {{"size", size}}) {}
};
// style: line | bar
class Chart : public Widget {
public:
    explicit Chart(const std::vector<double>& values = {}, const QString& style = QStringLiteral("line"),
                   const QString& color = QStringLiteral("accent"), int height = 120);
    void push(double value, int keep = 60);
};
// Своё рисование командами (координаты в пикселях виджета):
//   {"rect", x, y, w, h, color, radius}   {"circle", x, y, r, color}
//   {"line", x1, y1, x2, y2, color, width}
//   {"arc", x, y, r, startDeg, endDeg, color, width}
//   {"text", x, y, text, color, size}
class Canvas : public Widget {
public:
    explicit Canvas(const std::vector<QVariantList>& commands = {}, int height = 120);
    void draw(const std::vector<QVariantList>& commands);
};
// value - номер выбранной строки в исходном списке (-1 - нет).
// Клик по заголовку: по возрастанию -> по убыванию -> как было.
class Table : public Widget {
    Q_OBJECT
public:
    explicit Table(const QStringList& columns, const std::vector<QVariantList>& rows = {}, int height = 220);
    void setRows(const std::vector<QVariantList>& rows);
    QVariantList row(int index) const { return raw_.at(static_cast<size_t>(index)); }
    void sortBy(int column, bool descending = false);
public Q_SLOTS:
    void toggleSort(int column);
private:
    QVariantList order() const;
    std::vector<QVariantList> raw_;
};
struct ListItem {
    QString title, subtitle, icon;
    ListItem(const QString& t, const QString& s = {}, const QString& i = {}) : title(t), subtitle(s), icon(i) {}
    ListItem(const char* t) : title(QString::fromUtf8(t)) {}
};
class ListView : public Widget {
public:
    explicit ListView(const std::vector<ListItem>& items = {}, int height = 220, int value = -1);
    void setItems(const std::vector<ListItem>& items);
};

// ---------------------------------------------------------------------- ввод --
// variant: default | primary | danger | ghost
class Button : public Widget {
public:
    explicit Button(const QString& text = {}, std::function<void()> onClick = {}, const QString& icon = {},
                    const QString& variant = QStringLiteral("default"))
        : Widget("Button", {}, {{"text", text}, {"icon", icon}, {"variant", variant}}) {
        setOnClick(std::move(onClick));
    }
};
class IconButton : public Widget {
public:
    explicit IconButton(const QString& icon, std::function<void()> onClick = {}, bool active = false)
        : Widget("IconButton", {}, {{"icon", icon}, {"active", active}}) {
        setOnClick(std::move(onClick));
    }
};
class Switch : public Widget {
public:
    explicit Switch(const QString& text = {}, bool value = false)
        : Widget("Switch", {}, {{"text", text}, {"value", value}}) {}
};
class CheckBox : public Widget {
public:
    explicit CheckBox(const QString& text = {}, bool value = false)
        : Widget("CheckBox", {}, {{"text", text}, {"value", value}}) {}
};
class Radio : public Widget {
public:
    explicit Radio(const QStringList& options, int value = 0)
        : Widget("Radio", {}, {{"options", options}, {"value", value}}) {}
};
class Segmented : public Widget {
public:
    explicit Segmented(const QStringList& options, int value = 0)
        : Widget("Segmented", {}, {{"options", options}, {"value", value}}) {}
};
class ComboBox : public Widget {
public:
    explicit ComboBox(const QStringList& options, int value = 0)
        : Widget("ComboBox", {}, {{"options", options}, {"value", value}}) {}
};
struct SliderStyle {
    double step = 0.01;
    int decimals = 2;
    QString suffix;
};
class Slider : public Widget {
public:
    explicit Slider(const QString& text = {}, double value = 0.0, double minimum = 0.0, double maximum = 1.0,
                    const SliderStyle& style = {})
        : Widget("Slider", {}, {{"text", text}, {"value", value}, {"minimum", minimum}, {"maximum", maximum},
                                {"step", style.step}, {"decimals", style.decimals}, {"suffix", style.suffix}}) {}
};
class NumberBox : public Widget {
public:
    explicit NumberBox(int value = 0, int minimum = 0, int maximum = 100, int step = 1)
        : Widget("NumberBox", {}, {{"value", value}, {"minimum", minimum}, {"maximum", maximum}, {"step", step}}) {}
};
// on_change - при каждой правке, on_submit - по Enter.
class TextField : public Widget {
    Q_OBJECT
public:
    explicit TextField(const QString& value = {}, const QString& placeholder = {}, bool password = false)
        : Widget("TextField", {}, {{"value", value}, {"placeholder", placeholder}, {"password", password}}) {}
    void setOnSubmit(std::function<void(const QString&)> fn) { onSubmit_ = std::move(fn); }
public Q_SLOTS:
    void submit();
private:
    std::function<void(const QString&)> onSubmit_;
};
class TextArea : public Widget {
public:
    explicit TextArea(const QString& value = {}, const QString& placeholder = {}, int height = 100)
        : Widget("TextArea", {}, {{"value", value}, {"placeholder", placeholder}, {"height", height}}) {}
};
// Свой QML-файл (путь или qrc:/...) как обычный виджет. Внутри: property var node; node.p.<свойство>.
class Custom : public Widget {
public:
    explicit Custom(const QString& qmlFile, const QVariantMap& props = {}, Widgets kids = {});
    QString source() const override { return url_; }
private:
    QString url_;
};

// ------------------------------------------------------------- короткие имена --
inline auto column(Widgets k = {}, int spacing = 10, int padding = 0) { return make<Column>(std::move(k), spacing, padding); }
inline auto row(Widgets k = {}, int spacing = 10, int padding = 0) { return make<Row>(std::move(k), spacing, padding); }
inline auto grid(Widgets k = {}, int columns = 2, int spacing = 10) { return make<Grid>(std::move(k), columns, spacing); }
inline auto card(Widgets k = {}, const QString& title = {}, int spacing = 10) { return make<Card>(std::move(k), title, spacing); }
inline auto box(Widgets k = {}) { return make<Box>(std::move(k)); }
inline auto scroll(Widgets k = {}, int height = 200, int spacing = 8) { return make<Scroll>(std::move(k), height, spacing); }
inline auto tabs(const std::vector<Page>& pages, int value = 0) { return make<Tabs>(pages, value); }
inline auto expander(const QString& title, Widgets k = {}, bool value = false) { return make<Expander>(title, std::move(k), value); }
inline auto spacer() { return make<Spacer>(); }
inline auto divider() { return make<Divider>(); }
inline auto pages(const std::vector<Page>& p = {}, const PagesOptions& o = {}) { return make<Pages>(p, o); }
inline auto pageBar(const Ref<Pages>& p, const PageBarOptions& o = {}) { return make<PageBar>(p, o); }
inline auto pageBar(const QStringList& titles, const PageBarOptions& o = {}) { return make<PageBar>(titles, o); }
inline auto label(const QString& text = {}, const QString& style = QStringLiteral("body")) { return make<Label>(text, style); }
inline auto icon(const QString& name, int size = 20, const QString& color = QStringLiteral("text2")) { return make<Icon>(name, size, color); }
inline auto badge(const QString& text, const QString& color = QStringLiteral("accent")) { return make<Badge>(text, color); }
inline auto picture(const QString& path = {}, int height = 160) { return make<Picture>(path, height); }
inline auto progressBar(std::optional<double> value = 0.0, const QString& color = QStringLiteral("accent")) { return make<ProgressBar>(value, color); }
inline auto progressRing(double value = 0.0, int size = 72, const QString& color = QStringLiteral("accent")) { return make<ProgressRing>(value, size, color); }
inline auto spinner(int size = 28) { return make<Spinner>(size); }
inline auto chart(const std::vector<double>& values = {}, const QString& style = QStringLiteral("line"),
                  const QString& color = QStringLiteral("accent"), int height = 120) { return make<Chart>(values, style, color, height); }
inline auto canvas(const std::vector<QVariantList>& commands = {}, int height = 120) { return make<Canvas>(commands, height); }
inline auto table(const QStringList& columns, const std::vector<QVariantList>& rows = {}, int height = 220) { return make<Table>(columns, rows, height); }
inline auto listView(const std::vector<ListItem>& items = {}, int height = 220, int value = -1) { return make<ListView>(items, height, value); }
inline auto button(const QString& text = {}, std::function<void()> onClick = {}, const QString& iconName = {},
                   const QString& variant = QStringLiteral("default")) { return make<Button>(text, std::move(onClick), iconName, variant); }
inline auto iconButton(const QString& iconName, std::function<void()> onClick = {}, bool active = false) { return make<IconButton>(iconName, std::move(onClick), active); }
inline auto toggle(const QString& text = {}, bool value = false) { return make<Switch>(text, value); }
inline auto checkBox(const QString& text = {}, bool value = false) { return make<CheckBox>(text, value); }
inline auto radio(const QStringList& options, int value = 0) { return make<Radio>(options, value); }
inline auto segmented(const QStringList& options, int value = 0) { return make<Segmented>(options, value); }
inline auto comboBox(const QStringList& options, int value = 0) { return make<ComboBox>(options, value); }
inline auto slider(const QString& text = {}, double value = 0.0, double minimum = 0.0, double maximum = 1.0,
                   const SliderStyle& style = {}) { return make<Slider>(text, value, minimum, maximum, style); }
inline auto numberBox(int value = 0, int minimum = 0, int maximum = 100, int step = 1) { return make<NumberBox>(value, minimum, maximum, step); }
inline auto textField(const QString& value = {}, const QString& placeholder = {}, bool password = false) { return make<TextField>(value, placeholder, password); }
inline auto textArea(const QString& value = {}, const QString& placeholder = {}, int height = 100) { return make<TextArea>(value, placeholder, height); }
inline auto custom(const QString& qmlFile, const QVariantMap& props = {}, Widgets k = {}) { return make<Custom>(qmlFile, props, std::move(k)); }

}  // namespace uni::ui
