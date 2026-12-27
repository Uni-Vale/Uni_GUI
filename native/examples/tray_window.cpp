// Окно вместе с треем: закрытие прячет окно, работа продолжается.
//   tray_window            обычный запуск
//   tray_window --hidden   запуск сразу в трей
#include <uniwindow/app.h>

namespace ui = uni::ui;

int main(int argc, char** argv) {
    uni::App app(argc, argv, {.title = "Uni Background", .size = {720, 460}, .singleInstance = true});
    uni::Tray& tray = app.tray({.icon = "clock"});

    const auto pick = [&] {
        app.pickFolder([&](const uni::PickResult& r) {
            tray.notify("Папка", r ? r.path() : QStringLiteral("Выбор отменён"), {}, 5000, [&] { app.showWindow(); });
        });
    };

    tray.menu().action("Выбрать папку…", pick, {.icon = "folder"});
    tray.menu().toggle("Закрывать в трей", true, [&](bool on) { app.setCloseToTray(on); });

    app.setWidgets(ui::column({
        ui::label("Задача не запущена", "heading"),
        ui::label("Закройте окно крестиком: значок в трее останется. Щелчок по нему вернёт окно.", "caption"),
        ui::row({ui::button("Спрятать", [&] { app.hideWindow(); }),
                 ui::button("Выбрать папку", pick, "folder"),
                 ui::button("Выход", [&] { app.quit(); }, {}, "danger"),
                 ui::spacer()}),
    }));

    const bool hidden = QCoreApplication::arguments().contains("--hidden");
    return app.run(!hidden);
}
