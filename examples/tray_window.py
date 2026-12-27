"""Окно вместе с треем: закрытие прячет окно, работа продолжается.

    python tray_window.py            обычный запуск
    python tray_window.py --hidden   запуск сразу в трей
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from uniwindow import UniApp, ui

app = UniApp("Uni Background", size=(720, 460), single_instance=True)
tray = app.tray(icon="clock")

status = ui.Label("Задача не запущена", style="heading")


def pick() -> None:
    app.pick_folder(lambda r: tray.notify("Папка", r.paths[0] if r else "Выбор отменён",
                                          on_click=app.show_window))


tray.menu.action("Выбрать папку…", pick, icon="folder")
tray.menu.toggle("Закрывать в трей", True, lambda v: setattr(app, "close_to_tray", v))

app.set_widgets(ui.Column(
    status,
    ui.Label("Закройте окно крестиком: значок в трее останется. Щелчок по нему вернёт окно.", style="caption"),
    ui.Row(ui.Button("Спрятать", app.hide_window), ui.Button("Выбрать папку", pick, icon="folder"),
           ui.Button("Выход", app.quit, variant="danger"), ui.Spacer()),
))

if __name__ == "__main__":
    raise SystemExit(app.run(visible="--hidden" not in sys.argv))
