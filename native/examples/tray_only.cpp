// Только трей: окна нет совсем (QML и Qt Quick не подключаются).
#include <uniwindow/tray.h>

int main(int argc, char** argv) {
    uni::ensureApp(argc, argv);
    uni::Tray tray("Uni Tray", {.icon = "play", .onClick = uni::openMenu, .singleInstance = true});
    uni::Menu& menu = tray.menu();

    bool playing = false;
    uni::MenuCard* card = nullptr;
    const auto toggle = [&] {
        playing = !playing;
        card->setButtonIcon(1, playing ? "pause" : "play");
        tray.setIcon(playing ? "pause" : "play");
        card->update({.subtitle = playing ? "Играет" : "На паузе"});
    };

    card = menu.card("Название трека", "На паузе",
                     {.caption = "UNI TRAY",
                      .buttons = {{"prev", [&] { tray.notify("Назад"); }},
                                  {"play", toggle},
                                  {"next", [&] { tray.notify("Вперёд"); }}}});
    menu.separator();
    menu.slider("Громкость", 60, 0, 100, {}, {.step = 1, .decimals = 0, .suffix = "%"});
    menu.toggle("Уведомления", true);
    uni::Submenu* more = menu.submenu("Ещё", "settings");
    (*more)->radio({"Низкое качество", "Высокое качество"}, 1);
    (*more)->separator();
    uni::MenuProgress* progress = (*more)->progress("Загрузка", 0.4);
    int count = 0;
    (*more)->action("Значок: счётчик", [&] { tray.setBadge(++count); }, {.icon = "plus"});
    (*more)->action("Значок: прогресс", [&] { tray.setProgress(progress->value()); }, {.icon = "download"});
    (*more)->action("Мигать", [&] { tray.blink(); }, {.icon = "clock"});
    (*more)->action("Сбросить значок", [&] {
        tray.stopAnimation();
        count = 0;
        tray.clearBadge();
        tray.setProgress(std::nullopt);
    }, {.icon = "close"});
    menu.action("Уведомление", [&] {
        tray.notify("Uni Tray", "Щёлкните по мне", {}, 5000, [&] { tray.notify("Спасибо"); });
    }, {.icon = "info"});
    menu.separator();
    menu.action("Выход", [&] { tray.quit(); }, {.icon = "power"});

    return tray.run();
}
