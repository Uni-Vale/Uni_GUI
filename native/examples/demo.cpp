// Демо без единой строки QML.
#include <QFileInfo>
#include <uniwindow/app.h>

int main(int argc, char** argv) {
    uni::App app(argc, argv, {.title = "Uni Demo", .subtitle = "wrapper example", .singleInstance = true});

    const auto opened = [&](const QStringList& paths) {
        const QFileInfo file(paths.first());
        app.setHeader(file.fileName());
        app.placeholder(file.fileName(), QStringLiteral("Получено файлов: %1").arg(paths.size()), "check");
        if (QStringList{"png", "jpg", "jpeg", "webp", "bmp"}.contains(file.suffix().toLower()))
            app.setCover(paths.first());
    };
    const auto reset = [&] {
        app.setHeader({});
        app.setCover({});
        app.placeholder("Перетащите файл", "или запустите программу с путём к файлу");
        app.toast("Сброшено");
    };
    const auto askReset = [&] {
        app.confirm("Сбросить?", "Заголовок и фон будут очищены.", reset, "Сбросить", true);
    };

    app.titleButton("info", "О программе", [&] { app.toast("Uni Demo 0.1"); });
    app.titleButton("trash", "Сбросить (Delete)", askReset);
    app.bottomButton("fullscreen", "Во весь экран (F11)", [&] { app.toggleFullscreen(); });
    app.bottomButton("play", "Старт", [&] { app.toast("Старт"); }, uni::Zone::Center);
    app.bottomButton("zoomIn", "Уведомление об ошибке", [&] { app.toast("Пример ошибки", true); }, uni::Zone::Right);

    app.addSection("Приложение");
    app.addSwitch("autoplay", "Автозапуск", true,
                  [&](bool on) { app.toast(QStringLiteral("Автозапуск: %1").arg(on ? "да" : "нет")); });
    app.addSlider("volume", "Громкость", 0.8);

    app.placeholder("Перетащите файл", "или запустите программу с путём к файлу");
    app.shortcut("Delete", askReset);
    app.onDrop(opened);
    app.onOpen(opened);

    return app.run();
}
