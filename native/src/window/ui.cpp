#include "uniwindow/ui.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <stdexcept>

#include "uniwindow/common.h"

namespace uni::ui {

namespace {
// Виджеты, которые сейчас показывает QML. Пока элемент QML существует, объект
// удалять нельзя - даже если программа уже убрала его из дерева.
struct Shown { WidgetPtr widget; int count = 0; };
QHash<const Widget*, Shown>& shown() {
    static auto* map = new QHash<const Widget*, Shown>;    // без разрушения при выходе из процесса
    return *map;
}

QString fileUrl(const QString& path) {
    if (path.startsWith(QLatin1String("qrc:"))) return path;
    return QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toString();
}

bool isNumber(const QVariant& v) {
    switch (v.metaType().id()) {
    case QMetaType::Int: case QMetaType::UInt: case QMetaType::LongLong: case QMetaType::ULongLong:
    case QMetaType::Double: case QMetaType::Float: return true;
    default: return false;
    }
}

// Сравнение текста с учётом чисел внутри: "a9" < "a10".
int naturalCompare(const QString& left, const QString& right) {
    static const QRegularExpression digits(QStringLiteral("\\d+"));
    const QString a = left.toCaseFolded(), b = right.toCaseFolded();
    qsizetype i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (a[i].isDigit() && b[j].isDigit()) {
            auto take = [](const QString& s, qsizetype& pos) {
                while (pos < s.size() - 1 && s[pos] == u'0' && s[pos + 1].isDigit()) ++pos;
                const qsizetype start = pos;
                while (pos < s.size() && s[pos].isDigit()) ++pos;
                return s.mid(start, pos - start);
            };
            const QString x = take(a, i), y = take(b, j);
            if (x.size() != y.size()) return x.size() < y.size() ? -1 : 1;
            if (x != y) return x < y ? -1 : 1;
        } else {
            if (a[i] != b[j]) {
                // числа раньше текста, как в Python-версии
                if (a[i].isDigit() != b[j].isDigit()) return a[i].isDigit() ? -1 : 1;
                return a[i] < b[j] ? -1 : 1;
            }
            ++i; ++j;
        }
    }
    const qsizetype restA = a.size() - i, restB = b.size() - j;
    return restA == restB ? 0 : (restA < restB ? -1 : 1);
}

bool cellLess(const QVariant& a, const QVariant& b) {
    const bool na = isNumber(a), nb = isNumber(b);
    if (na && nb) return a.toDouble() < b.toDouble();
    if (na != nb) return na;
    return naturalCompare(a.toString(), b.toString()) < 0;
}

QString oneOf(const char* name, const QString& value, const QStringList& allowed) {
    if (!allowed.contains(value))
        throw std::invalid_argument(std::string(name) + ": unexpected value " + value.toStdString());
    return value;
}
}  // namespace

void releaseShownWidgets() { shown().clear(); }

Widget::Widget(const QString& qml, Widgets kids, const QVariantMap& props) : qml_(qml) {
    props_ = {{"visible", true}, {"enabled", true}, {"tooltip", ""}, {"stretch", QVariant()},
              {"width", 0}, {"height", 0}, {"animate", true}, {"clickable", false}};
    for (auto it = props.begin(); it != props.end(); ++it) props_.insert(it.key(), it.value());
    for (const WidgetPtr& kid : kids)
        if (!kid) throw std::invalid_argument("child widget is null");
    kids_ = std::move(kids);
    QQmlEngine::setObjectOwnership(this, QQmlEngine::CppOwnership);
}

Widget::~Widget() = default;

void Widget::set(const QString& name, const QVariant& value) {
    if (props_.contains(name) && props_.value(name) == value &&
        props_.value(name).metaType() == value.metaType())
        return;
    props_.insert(name, value);
    Q_EMIT changed();
}

void Widget::update(const QVariantMap& values) {
    for (auto it = values.begin(); it != values.end(); ++it) props_.insert(it.key(), it.value());
    Q_EMIT changed();
}

void Widget::setOnClick(std::function<void()> fn) {
    onClick_ = std::move(fn);
    set("clickable", static_cast<bool>(onClick_));
}

void Widget::add(const WidgetPtr& kid) {
    if (!kid) throw std::invalid_argument("child widget is null");
    kids_.push_back(kid);
    Q_EMIT kidsChanged();
}

void Widget::add(const Widgets& kids) {
    for (const WidgetPtr& kid : kids) add(kid);
}

void Widget::insert(int index, const WidgetPtr& kid) {
    if (!kid) throw std::invalid_argument("child widget is null");
    index = std::clamp(index, 0, int(kids_.size()));
    kids_.insert(kids_.begin() + index, kid);
    Q_EMIT kidsChanged();
}

void Widget::remove(const Widget* kid) {
    const auto it = std::find_if(kids_.begin(), kids_.end(), [kid](const WidgetPtr& p) { return p.get() == kid; });
    if (it == kids_.end()) return;
    const WidgetPtr keep = *it;       // жив, пока идут обработчики сигнала
    kids_.erase(it);
    Q_EMIT kidsChanged();
}

void Widget::clear() {
    const Widgets keep = std::exchange(kids_, {});
    Q_EMIT kidsChanged();
}

QString Widget::source() const {
    return QStringLiteral("qrc:/uniwindow/UniKit/widgets/%1.qml").arg(qml_);
}

QVariantList Widget::kidObjects() const {
    QVariantList out;
    for (const WidgetPtr& kid : kids_) out << QVariant::fromValue(static_cast<QObject*>(kid.get()));
    return out;
}

QVariant Widget::coerce(const QVariant& value) const {
    switch (props_.value("value").metaType().id()) {
    case QMetaType::Bool: return value.toBool();
    case QMetaType::Int: return int(std::llround(value.toDouble()));
    case QMetaType::Double: return value.toDouble();
    case QMetaType::QString: return value.toString();
    default: return value;
    }
}

void Widget::commit(const QVariant& raw) {
    const QVariant value = coerce(raw);
    if (props_.contains("value") && props_.value("value") == value) return;
    const auto keep = weak_from_this().lock();     // обработчик вправе убрать виджет
    props_.insert("value", value);
    Q_EMIT changed();
    uni::safeCall(onChange_, value);
}

void Widget::retain() {
    if (auto self = weak_from_this().lock()) {
        Shown& entry = shown()[this];
        entry.widget = std::move(self);
        ++entry.count;
    }
}

void Widget::release() {
    // отпускаем на следующем обороте цикла: дочерние элементы ещё разбираются
    const Widget* self = this;
    QTimer::singleShot(0, this, [self] {
        const auto it = shown().find(self);
        if (it == shown().end() || --it->count > 0) return;
        const WidgetPtr last = std::move(it->widget);   // удаление после выхода из map
        shown().erase(it);
    });
}

void Widget::click() {
    const auto keep = weak_from_this().lock();
    uni::safeCall(onClick_);
}

// ---------------------------------------------------------------- контейнеры --
Tabs::Tabs(const std::vector<Page>& pages, int value) : Widget("Tabs", {}, {{"value", value}}) {
    QStringList titles;
    for (const auto& [title, page] : pages) {
        titles << title;
        add(page);
    }
    props_.insert("titles", titles);
}

Pages::Pages(const std::vector<Page>& pages, const PagesOptions& options)
    : Widget("Pages", {}, {{"value", options.value}, {"duration", options.duration},
                           {"transition", oneOf("transition", options.transition, transitions)}}) {
    QStringList titles, icons;
    for (const auto& [title, page] : pages) {
        if (!page) throw std::invalid_argument("page is null");
        titles << title;
        icons << options.icons.value(int(kids_.size()));
        kids_.push_back(page);
    }
    props_.insert("titles", titles);
    props_.insert("icons", icons);
}

Widget* Pages::current() const {
    const int index = get("value").toInt();
    return index >= 0 && index < int(kids_.size()) ? kids_[size_t(index)].get() : nullptr;
}

int Pages::indexOf(const QString& title) const { return int(get("titles").toStringList().indexOf(title)); }

void Pages::show(int index) {
    const int count = int(kids_.size());
    if (index < -count || index >= count) throw std::out_of_range("page index");
    set("value", (index + count) % count);
}

void Pages::show(const QString& title) {
    const int index = indexOf(title);
    if (index < 0) throw std::invalid_argument("no page: " + title.toStdString());
    show(index);
}

void Pages::show(const Widget* page) {
    for (size_t i = 0; i < kids_.size(); ++i)
        if (kids_[i].get() == page) return show(int(i));
    throw std::invalid_argument("widget is not a page of this container");
}

void Pages::apply(const QStringList& titles, const QStringList& icons, const Widget* current) {
    int value = -1;
    for (size_t i = 0; i < kids_.size(); ++i)
        if (kids_[i].get() == current) value = int(i);
    if (value < 0) value = std::max(0, std::min(get("value").toInt(), int(kids_.size()) - 1));
    props_.insert("titles", titles);
    props_.insert("icons", icons);
    props_.insert("value", value);
    Q_EMIT kidsChanged();
    Q_EMIT changed();
}

void Pages::addPage(const QString& title, const WidgetPtr& page, const QString& icon, std::optional<int> at) {
    if (!page) throw std::invalid_argument("page is null");
    const Widget* now = current();
    const int index = std::clamp(at.value_or(int(kids_.size())), 0, int(kids_.size()));
    QStringList titles = get("titles").toStringList(), icons = get("icons").toStringList();
    titles.insert(index, title);
    icons.insert(index, icon);
    kids_.insert(kids_.begin() + index, page);
    apply(titles, icons, now);
}

void Pages::removePage(int index) {
    if (index < 0 || index >= int(kids_.size())) throw std::out_of_range("page index");
    const Widget* now = current();
    QStringList titles = get("titles").toStringList(), icons = get("icons").toStringList();
    titles.removeAt(index);
    icons.removeAt(index);
    const WidgetPtr keep = kids_[size_t(index)];
    kids_.erase(kids_.begin() + index);
    apply(titles, icons, now);
}

void Pages::add(const WidgetPtr& kid) { addPage(QStringLiteral("Страница %1").arg(kids_.size() + 1), kid); }
void Pages::insert(int index, const WidgetPtr& kid) {
    addPage(QStringLiteral("Страница %1").arg(kids_.size() + 1), kid, {}, index);
}
void Pages::remove(const Widget* kid) {
    for (size_t i = 0; i < kids_.size(); ++i)
        if (kids_[i].get() == kid) return removePage(int(i));
}
void Pages::clear() {
    const Widgets keep = std::exchange(kids_, {});
    apply({}, {}, nullptr);
}

namespace {
QVariantMap barProps(const QStringList& titles, const QStringList& icons, int value, const PageBarOptions& o) {
    return {{"titles", titles}, {"icons", icons}, {"value", value}, {"animated", o.animated},
            {"orientation", oneOf("orientation", o.orientation, {"horizontal", "vertical"})},
            {"style", oneOf("style", o.style, barStyles)}};
}
}  // namespace

PageBar::PageBar(const Ref<Pages>& pages, const PageBarOptions& options)
    : Widget("PageBar", {}, barProps(pages->get("titles").toStringList(), pages->get("icons").toStringList(),
                                     pages->get("value").toInt(), options)),
      pages_(pages) {
    connect(pages.get(), &Widget::changed, this, [this] { follow(); });
}

PageBar::PageBar(const QStringList& titles, const PageBarOptions& options)
    : Widget("PageBar", {}, barProps(titles, options.icons, options.value, options)) {}

void PageBar::follow() {
    if (const auto pages = pages_.lock())
        update({{"titles", pages->get("titles")}, {"icons", pages->get("icons")}, {"value", pages->get("value")}});
}

void PageBar::commit(const QVariant& value) {
    if (const auto pages = pages_.lock()) {
        pages->commit(value);
        uni::safeCall(onChange_, pages->get("value"));
    } else {
        Widget::commit(value);
    }
}

// ---------------------------------------------------------------- показ данных --
Picture::Picture(const QString& path, int height) : Widget("Picture", {}, {{"url", ""}, {"height", height}}) {
    load(path);
}
void Picture::load(const QString& path) { set("url", path.isEmpty() ? QString() : fileUrl(path)); }

namespace {
QVariantList toList(const std::vector<double>& values) {
    QVariantList out;
    for (double v : values) out << v;
    return out;
}
QVariantList toList(const std::vector<QVariantList>& rows) {
    QVariantList out;
    for (const QVariantList& row : rows) out << QVariant(row);
    return out;
}
QVariantList toList(const std::vector<ListItem>& items) {
    QVariantList out;
    for (const ListItem& i : items) out << QVariantMap{{"title", i.title}, {"subtitle", i.subtitle}, {"icon", i.icon}};
    return out;
}
}  // namespace

Chart::Chart(const std::vector<double>& values, const QString& style, const QString& color, int height)
    : Widget("Chart", {}, {{"values", toList(values)}, {"style", style}, {"color", color}, {"height", height}}) {}

void Chart::push(double value, int keep) {
    QVariantList values = get("values").toList();
    values << value;
    while (values.size() > std::max(0, keep)) values.removeFirst();
    set("values", values);
}

Canvas::Canvas(const std::vector<QVariantList>& commands, int height)
    : Widget("Canvas", {}, {{"commands", toList(commands)}, {"height", height}}) {}
void Canvas::draw(const std::vector<QVariantList>& commands) { set("commands", toList(commands)); }

Table::Table(const QStringList& columns, const std::vector<QVariantList>& rows, int height)
    : Widget("Table", {}, {{"columns", columns}, {"rows", QVariantList()}, {"order", QVariantList()},
                           {"sort_column", -1}, {"descending", false}, {"sortable", true},
                           {"height", height}, {"value", -1}}) {
    setRows(rows);
}

void Table::setRows(const std::vector<QVariantList>& rows) {
    raw_ = rows;
    const qsizetype columns = get("columns").toStringList().size();
    QVariantList texts;
    for (const QVariantList& row : raw_) {
        QStringList cells;
        for (const QVariant& cell : row) cells << cell.toString();
        while (cells.size() < columns) cells << QString();
        texts << QVariant(cells);
    }
    props_.insert("rows", texts);
    props_.insert("value", -1);
    update({{"order", order()}});
}

QVariantList Table::order() const {
    std::vector<int> index(raw_.size());
    std::iota(index.begin(), index.end(), 0);
    const int column = get("sort_column").toInt();
    if (column >= 0 && column < get("columns").toStringList().size()) {
        const bool descending = get("descending").toBool();
        std::stable_sort(index.begin(), index.end(), [&](int a, int b) {
            const QVariant x = raw_[size_t(a)].value(column), y = raw_[size_t(b)].value(column);
            return descending ? cellLess(y, x) : cellLess(x, y);
        });
    }
    QVariantList out;
    for (int i : index) out << i;
    return out;
}

void Table::sortBy(int column, bool descending) {
    props_.insert("sort_column", column);
    props_.insert("descending", descending);
    update({{"order", order()}});
}

void Table::toggleSort(int column) {
    if (!get("sortable").toBool()) return;
    if (column != get("sort_column").toInt()) sortBy(column);
    else if (!get("descending").toBool()) sortBy(column, true);
    else sortBy(-1);
}

ListView::ListView(const std::vector<ListItem>& items, int height, int value)
    : Widget("ListView", {}, {{"items", toList(items)}, {"height", height}, {"value", value}}) {}
void ListView::setItems(const std::vector<ListItem>& items) { update({{"items", toList(items)}, {"value", -1}}); }

// ---------------------------------------------------------------------- ввод --
void TextField::submit() {
    const auto keep = weak_from_this().lock();
    uni::safeCall(onSubmit_, get("value").toString());
}

Custom::Custom(const QString& qmlFile, const QVariantMap& props, Widgets kids)
    : Widget(QString(), std::move(kids), props), url_(fileUrl(qmlFile)) {}

}  // namespace uni::ui
