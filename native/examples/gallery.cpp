// Галерея: все виджеты и три способа сделать свой.
#include <QTimer>
#include <cmath>
#include <uniwindow/app.h>

namespace ui = uni::ui;
using ui::Widgets;

// Способ 1: функция, собирающая готовые виджеты --------------------------------
static ui::WidgetPtr labeled(const QString& text, const ui::WidgetPtr& widget) {
    return ui::row({ui::label(text).with("width", 110).with("stretch", false), widget});
}

// Способ 2: класс со своим поведением -----------------------------------------
class Stat : public ui::Card {
public:
    Stat(const QString& title, const QString& value, const std::vector<double>& history)
        : ui::Card({}, title), number_(ui::label(value, "title")), graph_(ui::chart(history, "line", "accent", 50)) {
        add(number_);
        add(graph_);
    }
    void feed(double x) {
        number_->setText(QStringLiteral("%1%").arg(x, 0, 'f', 0));
        graph_->push(x, 30);
    }

private:
    ui::Ref<ui::Label> number_;
    ui::Ref<ui::Chart> graph_;
};

// Способ 3: свой вид из примитивов Box + Icon + Label ---------------------------
static ui::WidgetPtr tile(uni::App& app, const QString& icon, const QString& title, const QString& text) {
    return ui::box({ui::icon(icon, 24, "accent"),
                    ui::column({ui::label(title, "heading"), ui::label(text, "caption")}, 2)})
        .with("horizontal", true).with("spacing", 12).with("color", "#0AFFFFFF").with("hover", "#1FFFFFFF")
        .with("border", "border")
        .onClick([&app, title] { app.toast(title); });
}

int main(int argc, char** argv) {
    uni::App app(argc, argv, {.title = "Uni Gallery", .subtitle = "widgets", .size = {1000, 720}});

    auto status = ui::badge("готово", "success");
    auto progress = ui::progressBar(0.35);
    auto ring = ui::progressRing(0.35);
    auto cpu = ui::make<Stat>("Нагрузка", "35%", std::vector<double>{20, 30, 25, 40, 35});

    const auto openDialog = [&] {
        auto name = ui::textField({}, "Название");
        app.dialog("Новый элемент", ui::column({name, ui::checkBox("Избранное")}),
                   [&app, name] {
                       const QString text = name->value().toString();
                       app.toast("Создано: " + (text.isEmpty() ? QStringLiteral("без названия") : text));
                   },
                   "Создать");
    };

    auto nameField = ui::textField({}, "Введите имя");
    nameField->setOnSubmit([&](const QString& v) { app.toast(v); });

    auto inputs = ui::column({ui::grid({
        ui::card({
            ui::row({ui::button("Основная", [&] { app.toast("Основная"); }, {}, "primary"),
                     ui::button("Обычная", openDialog, "plus"),
                     ui::button("Удалить", {}, {}, "danger"),
                     ui::iconButton("settings").with("tooltip", "Кнопка-иконка")}),
            ui::toggle("Уведомления", true),
            ui::checkBox("Запомнить выбор"),
            ui::radio({"Низкое", "Высокое"}),
            ui::segmented({"День", "Неделя", "Месяц"}),
        }, "Кнопки и выбор"),
        ui::card({
            labeled("Имя", nameField),
            labeled("Формат", ui::comboBox({"PNG", "JPEG", "WebP"})),
            labeled("Копий", ui::numberBox(1, 1, 99)),
            ui::slider("Уровень", 0.35).onChange([progress, ring](double v) {
                progress->setValue(v);
                ring->setValue(v);
            }),
            ui::textArea({}, "Заметка", 80),
        }, "Ввод"),
    }, 2, 12)});

    std::vector<QVariantList> files;
    std::vector<ui::ListItem> tracks;
    for (int i = 1; i < 30; ++i) {
        files.push_back({QStringLiteral("photo_%1.png").arg(i), QStringLiteral("%1 КБ").arg(i * 37), "PNG"});
        tracks.push_back({QStringLiteral("Трек %1").arg(i), "3:45", "play"});
    }
    auto data = ui::column({
        ui::grid({cpu,
                  ui::card({ui::row({ring, ui::spinner(), status, ui::spacer()}), progress,
                            ui::progressBar(std::nullopt)}, "Ход работы")}, 2, 12),
        ui::grid({ui::table({"Файл", "Размер", "Тип"}, files), ui::listView(tracks)}, 2, 12),
        ui::chart({3, 7, 4, 9, 6, 8, 5}, "bar", "blue"),
    }, 12);

    auto gauge = ui::canvas({{"arc", 70, 65, 50, 135, 405, "track", 8},
                             {"arc", 70, 65, 50, 135, 324, "accent", 8},
                             {"text", 56, 70, "70%", "text", 16}});
    auto custom = ui::column({
        tile(app, "folder", "Плитка из примитивов", "Box + Icon + Label"),
        ui::card({gauge}, "Canvas: рисование из C++"),
        ui::expander("Дополнительно", {ui::label("Скрытое содержимое"), ui::toggle("Ещё параметр")}),
        ui::card({ui::custom("qrc:/gallery/Stars.qml", {{"value", 3}})
                      .onChange([&](int v) { app.toast(QStringLiteral("Оценка: %1").arg(v)); })}, "Свой QML"),
    }, 12);

    // Окно, конвейер и выбор файлов ----------------------------------------------
    auto picked = ui::label("Ничего не выбрано", "mono");
    const auto showResult = [picked](const uni::PickResult& r) {
        picked->setText(r ? r.paths.join('\n') : "Отменено: " + r.reason);
    };
    const auto flag = [&](const char* name, const QString& text) {
        return ui::toggle(text, app.features().get(name))
            .onChange([&app, name](bool v) { app.features().set(name, v); });
    };

    auto info = ui::table({"Параметр", "Значение"}, {}, 300);
    app.onReady([info](const QVariantMap& d) {
        std::vector<QVariantList> rows;
        for (auto it = d.begin(); it != d.end(); ++it) {
            if (it.key() == "notes") continue;
            const QString text = it.value().metaType().id() == QMetaType::QStringList
                                     ? it.value().toStringList().join(", ") : it.value().toString();
            rows.push_back({it.key(), text});
        }
        info->setRows(rows);
    });

    auto system = ui::grid({
        ui::card({flag("resizable_width", "Ширина меняется"), flag("resizable_height", "Высота меняется"),
                  flag("movable", "Перемещение"), flag("maximizable", "Развернуть"),
                  flag("minimizable", "Свернуть"), flag("fullscreen", "Полный экран (F11)"),
                  flag("closable", "Закрытие пользователем"), flag("always_on_top", "Поверх всех окон")},
                 "Функции окна"),
        ui::column({
            ui::card({ui::row({
                          ui::button("Файлы", [&, showResult] {
                              app.pickFiles(showResult, {.types = {{"Картинки", {"png", "jpg", "jpeg", "webp"}},
                                                                   {"Все файлы", {"*"}}}});
                          }),
                          ui::button("Папка", [&, showResult] { app.pickFolder(showResult); }),
                          ui::button("Сохранить", [&, showResult] {
                              app.pickSave(showResult, {.types = {{"Текст", {"txt"}}, {"JSON", {"json"}}},
                                                        .name = "report"});
                          })}),
                      picked}, "Выбор файлов"),
            info}, 12),
    }, 2, 12);

    // Анимации, страницы и панель страниц -----------------------------------------
    auto items = ui::column();
    int counter = 0;
    const std::function<void()> addItem = [&] {
        auto card = ui::card();
        // сырые указатели: Ref на карточку внутри её же кнопки образовал бы цикл
        ui::Column* list = items.get();
        ui::Card* self = card.get();
        card->add(ui::row({ui::label(QStringLiteral("Элемент %1").arg(++counter)),
                           ui::iconButton("close", [list, self] { list->remove(self); }).with("tooltip", "Убрать")}));
        items->insert(0, card);
    };
    for (int i = 0; i < 3; ++i) addItem();

    Widgets tiles;
    for (int i = 1; i < 5; ++i) tiles.push_back(tile(app, "image", QStringLiteral("Плитка %1").arg(i), "страница 2"));

    ui::Column* list = items.get();
    auto pages = ui::pages({
        {"Список", ui::column({ui::row({ui::button("Добавить", addItem, "plus", "primary"),
                                        ui::button("Очистить", [list] { list->clear(); }), ui::spacer()}),
                               items})},
        {"Плитки", ui::grid(tiles)},
        {"Заметка", ui::card({ui::textArea({}, "Текст сохраняется при переключении", 140)}, "Заметка")},
    }, {.transition = "slide", .icons = {"queue", "image", "copy"}});
    auto topBar = ui::pageBar(pages);
    auto sideBar = ui::pageBar(pages, {.orientation = "vertical", .style = "line"});

    ui::PageBar* top = topBar.get();
    ui::PageBar* side = sideBar.get();
    ui::Pages* book = pages.get();
    auto animation = ui::column({
        ui::card({
            labeled("Переход", ui::comboBox(ui::transitions, ui::transitions.indexOf("slide"))
                                   .onChange([book](int i) { book->set("transition", ui::transitions.value(i)); })),
            labeled("Выделение", ui::segmented(ui::barStyles).onChange([top, side](int i) {
                top->set("style", ui::barStyles.value(i));
                side->set("style", ui::barStyles.value(i));
            })),
            ui::toggle("Выделение переезжает плавно", true).onChange([top, side](bool v) {
                top->set("animated", v);
                side->set("animated", v);
            }),
            ui::toggle("Анимация появления и удаления", true)
                .onChange([&](bool v) { app.setWidgetAnimations(v); }),
        }, "Настройки"),
        topBar,
        ui::row({sideBar, pages}, 14),
    }, 12);

    app.setWidgets(ui::column({ui::tabs({{"Ввод", inputs}, {"Данные", data}, {"Свои", custom},
                                         {"Система", system}, {"Страницы", animation}})}, 10, 4));

    int tick = 0;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&] { cpu->feed(50 + 35 * std::sin(++tick / 3.0)); });
    timer.start(1000);

    return app.run();
}
