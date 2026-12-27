"""Только трей: окна нет совсем."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from uniwindow import Tray

tray = Tray("Uni Tray", icon="play", single_instance=True, on_click="menu")
menu = tray.menu
playing = [False]


def toggle() -> None:
    playing[0] = not playing[0]
    card.set_icon(1, "pause" if playing[0] else "play")
    tray.icon = "pause" if playing[0] else "play"
    card.update(subtitle="Играет" if playing[0] else "На паузе")


card = menu.card("Название трека", "На паузе", caption="UNI TRAY",
                 buttons=[("prev", lambda: tray.notify("Назад")), ("play", toggle),
                          ("next", lambda: tray.notify("Вперёд"))])
menu.separator()
menu.slider("Громкость", 60, 0, 100, lambda v: None, step=1, decimals=0, suffix="%")
menu.toggle("Уведомления", True)
more = menu.submenu("Ещё", icon="settings")
more.radio(["Низкое качество", "Высокое качество"], 1)
more.separator()
progress = more.progress("Загрузка", 0.4)
more.action("Значок: счётчик", lambda: setattr(tray, "badge", (tray.badge or 0) + 1), icon="plus")
more.action("Значок: прогресс", lambda: setattr(tray, "progress", progress.value), icon="download")
more.action("Мигать", tray.blink, icon="clock")
more.action("Сбросить значок", lambda: (tray.stop_animation(), setattr(tray, "badge", None),
                                        setattr(tray, "progress", None)), icon="close")
menu.action("Уведомление", lambda: tray.notify("Uni Tray", "Щёлкните по мне",
                                               on_click=lambda: tray.notify("Спасибо")), icon="info")
menu.separator()
menu.action("Выход", tray.quit, icon="power")

if __name__ == "__main__":
    raise SystemExit(tray.run())
