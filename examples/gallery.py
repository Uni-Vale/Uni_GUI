"""Галерея: все виджеты и три способа сделать свой."""
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from PySide6.QtCore import QTimer

from uniwindow import UniApp, ui

app = UniApp("Uni Gallery", subtitle="widgets", size=(1000, 720))


# Способ 1: функция, собирающая готовые виджеты ------------------------------
def labeled(text: str, widget: ui.Widget) -> ui.Widget:
    return ui.Row(ui.Label(text, width=110, stretch=False), widget)


# Способ 2: класс со своим поведением ---------------------------------------
class Stat(ui.Card):
    def __init__(self, title: str, value: str, history: list[float]) -> None:
        super().__init__(title=title)
        self.number = ui.Label(value, style="title")
        self.graph = ui.Chart(history, height=50)
        self.add(self.number, self.graph)

    def feed(self, x: float) -> None:
        self.number.text = f"{x:.0f}%"
        self.graph.push(x, keep=30)


# Способ 3: свой вид из примитивов Box + Icon + Label -----------------------
def tile(icon: str, title: str, text: str) -> ui.Widget:
    return ui.Box(ui.Icon(icon, size=24, color="accent"),
                  ui.Column(ui.Label(title, style="heading"), ui.Label(text, style="caption"), spacing=2),
                  horizontal=True, spacing=12, color="#0AFFFFFF", hover="#1FFFFFFF", border="border",
                  on_click=lambda: app.toast(title))


status = ui.Badge("готово", color="success")
progress = ui.ProgressBar(0.35)
ring = ui.ProgressRing(0.35)
cpu = Stat("Нагрузка", "35%", [20, 30, 25, 40, 35])


def set_level(value: float) -> None:
    progress.value = ring.value = value


def open_dialog() -> None:
    name = ui.TextField(placeholder="Название")
    app.dialog("Новый элемент", ui.Column(name, ui.CheckBox("Избранное")),
               lambda: app.toast(f"Создано: {name.value or 'без названия'}"), ok_text="Создать")


inputs = ui.Column(ui.Grid(
    ui.Card(
        ui.Row(ui.Button("Основная", lambda: app.toast("Основная"), variant="primary"),
               ui.Button("Обычная", open_dialog, icon="plus"),
               ui.Button("Удалить", variant="danger"),
               ui.IconButton("settings", tooltip="Кнопка-иконка")),
        ui.Switch("Уведомления", True),
        ui.CheckBox("Запомнить выбор"),
        ui.Radio(["Низкое", "Высокое"]),
        ui.Segmented(["День", "Неделя", "Месяц"]),
        title="Кнопки и выбор"),
    ui.Card(
        labeled("Имя", ui.TextField(placeholder="Введите имя", on_submit=lambda v: app.toast(v))),
        labeled("Формат", ui.ComboBox(["PNG", "JPEG", "WebP"])),
        labeled("Копий", ui.NumberBox(1, 1, 99)),
        ui.Slider("Уровень", 0.35, on_change=set_level),
        ui.TextArea(placeholder="Заметка", height=80),
        title="Ввод"),
), spacing=12)

data = ui.Column(
    ui.Grid(cpu,
            ui.Card(ui.Row(ring, ui.Spinner(), status, ui.Spacer()), progress, ui.ProgressBar(None), title="Ход работы"),
            columns=2, spacing=12),
    ui.Grid(ui.Table(["Файл", "Размер", "Тип"], [[f"photo_{i}.png", f"{i * 37} КБ", "PNG"] for i in range(1, 30)]),
            ui.ListView([dict(title=f"Трек {i}", subtitle="3:45", icon="play") for i in range(1, 30)]),
            spacing=12),
    ui.Chart([3, 7, 4, 9, 6, 8, 5], style="bar", color="blue"),
    spacing=12)

gauge = ui.Canvas([("arc", 70, 65, 50, 135, 405, "track", 8),
                   ("arc", 70, 65, 50, 135, 324, "accent", 8),
                   ("text", 56, 70, "70%", "text", 16)], height=120)
custom = ui.Column(
    tile("folder", "Плитка из примитивов", "Box + Icon + Label"),
    ui.Card(gauge, title="Canvas: рисование из Python"),
    ui.Expander("Дополнительно", ui.Label("Скрытое содержимое"), ui.Switch("Ещё параметр")),
    ui.Card(ui.Custom(Path(__file__).with_name("Stars.qml"), value=3,
                      on_change=lambda v: app.toast(f"Оценка: {v}")), title="Свой QML"),
    spacing=12)



# Окно, конвейер и выбор файлов ----------------------------------------------
picked = ui.Label("Ничего не выбрано", style="mono")


def show_result(result) -> None:
    picked.text = "\n".join(result.paths) if result else f"Отменено: {result.reason}"


def toggle(name: str, text: str) -> ui.Widget:
    return ui.Switch(text, getattr(app.features, name),
                     on_change=lambda v: setattr(app.features, name, v))


info = ui.Table(["Параметр", "Значение"], height=300)
app.on_ready(lambda d: info.set_rows([[k, v] for k, v in d.items() if k != "notes"]))

system = ui.Grid(
    ui.Card(toggle("resizable_width", "Ширина меняется"), toggle("resizable_height", "Высота меняется"),
            toggle("movable", "Перемещение"), toggle("maximizable", "Развернуть"),
            toggle("minimizable", "Свернуть"), toggle("fullscreen", "Полный экран (F11)"),
            toggle("closable", "Закрытие пользователем"), toggle("always_on_top", "Поверх всех окон"),
            title="Функции окна"),
    ui.Column(
        ui.Card(ui.Row(ui.Button("Файлы", lambda: app.pick_files(
                    show_result, types={"Картинки": ["png", "jpg", "jpeg", "webp"], "Все файлы": ["*"]})),
                       ui.Button("Папка", lambda: app.pick_folder(show_result)),
                       ui.Button("Сохранить", lambda: app.pick_save(
                           show_result, types={"Текст": ["txt"], "JSON": ["json"]}, name="report"))),
                picked, title="Выбор файлов"),
        info, spacing=12),
    spacing=12)

# Анимации, страницы и панель страниц -----------------------------------------
items = ui.Column()
counter = [0]


def add_item() -> None:
    counter[0] += 1
    card = ui.Card()
    card.add(ui.Row(ui.Label(f"Элемент {counter[0]}"),
                    ui.IconButton("close", lambda: items.remove(card), tooltip="Убрать")))
    items.insert(0, card)


for _ in range(3):
    add_item()

pages = ui.Pages({
    "Список": ui.Column(ui.Row(ui.Button("Добавить", add_item, icon="plus", variant="primary"),
                               ui.Button("Очистить", items.clear), ui.Spacer()), items),
    "Плитки": ui.Grid(*[tile("image", f"Плитка {i}", "страница 2") for i in range(1, 5)]),
    "Заметка": ui.Card(ui.TextArea(placeholder="Текст сохраняется при переключении", height=140), title="Заметка"),
}, transition="slide", icons=["queue", "image", "copy"])
top_bar = ui.PageBar(pages, style="pill")
side_bar = ui.PageBar(pages, orientation="vertical", style="line")


def set_bar_style(i: int) -> None:
    top_bar.style = side_bar.style = ui.BAR_STYLES[i]


animation = ui.Column(
    ui.Card(
        labeled("Переход", ui.ComboBox(list(ui.TRANSITIONS), ui.TRANSITIONS.index("slide"),
                                      on_change=lambda i: setattr(pages, "transition", ui.TRANSITIONS[i]))),
        labeled("Выделение", ui.Segmented(list(ui.BAR_STYLES), on_change=set_bar_style)),
        ui.Switch("Выделение переезжает плавно", True,
                  on_change=lambda v: (setattr(top_bar, "animated", v), setattr(side_bar, "animated", v))),
        ui.Switch("Анимация появления и удаления", True,
                  on_change=lambda v: setattr(app, "widget_animations", v)),
        title="Настройки"),
    top_bar, ui.Row(side_bar, pages, spacing=14), spacing=12)

app.set_widgets(ui.Column(ui.Tabs({"Ввод": inputs, "Данные": data, "Свои": custom, "Система": system,
                                   "Страницы": animation}), padding=4))

tick = [0]
timer = QTimer()
timer.timeout.connect(lambda: (tick.__setitem__(0, tick[0] + 1), cpu.feed(50 + 35 * math.sin(tick[0] / 3))))
timer.start(1000)

if __name__ == "__main__":
    raise SystemExit(app.run())
