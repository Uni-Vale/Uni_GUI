"""Демо без единой строки QML."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from uniwindow import UniApp

app = UniApp("Uni Demo", subtitle="wrapper example", size=(1000, 680), single_instance=True)


def opened(paths: list[str]) -> None:
    name = Path(paths[0]).name
    app.set_header(name)
    app.placeholder(name, f"Получено файлов: {len(paths)}", icon="check")
    if Path(paths[0]).suffix.lower() in (".png", ".jpg", ".jpeg", ".webp", ".bmp"):
        app.set_cover(paths[0])


def ask_reset() -> None:
    app.confirm("Сбросить?", "Заголовок и фон будут очищены.", reset, ok_text="Сбросить", danger=True)


def reset() -> None:
    app.set_header("")
    app.set_cover(None)
    app.placeholder("Перетащите файл", "или запустите программу с путём к файлу")
    app.toast("Сброшено")


app.title_button("info", "О программе", lambda: app.toast("Uni Demo 0.1"))
app.title_button("trash", "Сбросить (Delete)", ask_reset)
app.bottom_button("fullscreen", "Во весь экран (F11)", app.toggle_fullscreen)
app.bottom_button("play", "Старт", lambda: app.toast("Старт"), zone="center")
app.bottom_button("zoomIn", "Уведомление об ошибке", lambda: app.toast("Пример ошибки", error=True), zone="right")

app.section("Приложение")
app.switch("autoplay", "Автозапуск", True, on_change=lambda v: app.toast(f"Автозапуск: {v}"))
app.slider("volume", "Громкость", 0.8)

app.placeholder("Перетащите файл", "или запустите программу с путём к файлу")
app.shortcut("Delete", ask_reset)
app.on_drop(opened)
app.on_open(opened)

raise SystemExit(app.run())
