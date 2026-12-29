# Uni_GUI

**Uni_GUI** is a shared GUI framework for building applications with a consistent UNI interface. It provides Python and C++ APIs on top of **Qt 6**, with a common QML component library (`UniKit`) shared by both implementations.

The project is designed to let an application focus on its own functionality while Uni_GUI handles the surrounding interface: the application window, title and bottom bars, settings, dialogs, notifications, tray integration, reusable widgets, and platform-specific window effects.

Repository: https://github.com/Uni-Vale/Uni_GUI

---

## Русский

### О проекте

**Uni_GUI** — общая GUI-обёртка для унификации внешнего вида и поведения приложений экосистемы UNI. Проект предоставляет две реализации — Python и C++ — поверх Qt 6. Обе используют общую библиотеку QML-компонентов `UniKit`, поэтому базовые элементы интерфейса могут иметь единый вид независимо от языка приложения.

Обёртка берёт на себя стандартную инфраструктуру приложения: создание окна, панели управления, настройки, диалоги, уведомления, системный трей, обработку файлов и построение интерфейса из готовых компонентов.

### Возможности

- **Единая оболочка окна:** заголовок, подзаголовок, верхняя и нижняя панели, область содержимого и настройки окна.
- **Настраиваемые элементы управления:** кнопки в верхней и нижней панелях, пользовательские действия и обратные вызовы.
- **Параметры окна:** изменение размеров, сворачивание, разворачивание, полноэкранный режим, закрепление поверх других окон и настройка доступности отдельных функций.
- **Системный трей:** собственная иконка, контекстное меню, подменю, переключатели, радиокнопки, слайдеры, прогресс, карточки с кнопками и уведомления.
- **Работа с окном и треем:** возможность скрывать окно в трей при закрытии и продолжать работу приложения в фоне.
- **Настройки приложения:** переключатели и слайдеры с автоматическим сохранением значений.
- **Диалоги и уведомления:** подтверждения действий, пользовательские диалоги и toast-уведомления, в том числе сообщения об ошибках.
- **Работа с файлами:** выбор файлов, нескольких файлов, папок и места сохранения; фильтры типов файлов.
- **Drag & Drop и открытие файлов:** обработчики перетаскивания файлов в окно и передачи путей при запуске/повторном открытии приложения.
- **Горячие клавиши:** регистрация сочетаний клавиш для действий приложения.
- **Собственные QML-страницы:** возможность заменить стандартную область содержимого пользовательской QML-страницей и передать в неё объекты контекста.
- **Готовые виджеты:** контейнеры, карточки, вкладки и страницы, кнопки, поля ввода, переключатели, слайдеры, таблицы, списки, графики, индикаторы прогресса и другие элементы.
- **Анимации интерфейса:** управление анимациями окна и появления/удаления виджетов.
- **Графический backend:** выбор и настройка backend Qt Quick, включая автоматический режим и варианты D3D11, D3D12, OpenGL, Vulkan и Software.
- **Платформенные эффекты:** отдельные реализации эффектов для Windows и Linux.

### Архитектура

В репозитории находятся две реализации API и общая QML-библиотека:

| Каталог | Назначение |
|---|---|
| `uniwindow/` | Python-пакет `uniwindow` |
| `uniwindow/qml/UniKit/` | Общие QML-компоненты и виджеты |
| `native/include/uniwindow/` | Публичные C++-заголовки |
| `native/src/` | Реализация C++-библиотек |
| `native/examples/` | Примеры для C++ |
| `native/tests/` | Тесты C++ |
| `examples/` | Примеры для Python |

#### Python

Python API предоставляет основной класс `UniApp`, набор виджетов `uniwindow.ui`, а также отдельные классы для системного трея, меню, настроек, выбора файлов и функций окна.

Пакет использует PySide6. QML-компоненты `UniKit` включаются в пакет как package data.

#### C++

C++ API находится в пространстве имён `uni` и `uni::ui`. Сборка разделяет функциональность на две библиотеки:

- `uniwindow::tray` — системный трей и меню. Не требует Qt Quick и QML.
- `uniwindow::window` — полноценная оконная оболочка и виджеты. Использует `uniwindow::tray` и Qt Quick.

Это позволяет подключать только трей, если приложению не требуется отдельное окно.

### Требования

**Python-версия**
- Python 3.10 или новее.
- PySide6 6.11.1 (устанавливается как зависимость пакета).
- Qt Quick / QML-компоненты поставляются вместе с пакетом.

**C++-версия**
- C++20.
- CMake 3.21 или новее.
- Qt 6.5 или новее.
- Для оконной библиотеки: Qt Qml, Quick и QuickControls2.
- Для сборки под Windows: Visual Studio / MSVC с C++-инструментами и `windeployqt`.
- Для Linux: GCC или Clang и системные графические зависимости Qt. Для полноценной работы в Wayland-сессии нужна сборка Qt с Wayland platform plugin.

### Установка Python-пакета

Из корня репозитория:

```bash
python -m pip install .
```

Либо в режиме разработки:

```bash
python -m pip install -e .
```

Минимальный пример:

```python
from uniwindow import UniApp, ui

app = UniApp(
    "My Application",
    subtitle="Powered by Uni_GUI",
    size=(1000, 680),
)

app.title_button("info", "About", lambda: app.toast("Hello from Uni_GUI"))
app.bottom_button("fullscreen", "Toggle fullscreen", app.toggle_fullscreen)

app.set_widgets(
    ui.Column(
        ui.Label("Welcome", style="heading"),
        ui.Button("Show notification", lambda: app.toast("It works!")),
        spacing=12,
        padding=16,
    )
)

raise SystemExit(app.run())
```

### Основные элементы Python API

- `UniApp` — создание и управление окном приложения.
- `app.title_button()` / `app.bottom_button()` — добавление кнопок в панели.
- `app.section()`, `app.switch()`, `app.slider()`, `app.button()` — добавление элементов в панель настроек.
- `app.set_widgets()` — установка дерева стандартных виджетов.
- `app.set_content()` — подключение собственной QML-страницы.
- `app.tray()` — создание системного трея.
- `app.toast()` / `app.confirm()` / `app.dialog()` — уведомления и диалоги.
- `app.pick_file()`, `app.pick_files()`, `app.pick_folder()`, `app.pick_save()` — выбор файлов и папок.
- `app.on_drop()` / `app.on_open()` — обработка переданных приложению файлов.
- `app.shortcut()` — регистрация горячей клавиши.
- `app.call_soon()` — безопасная передача вызова в GUI-поток.

Виджеты создаются через `uniwindow.ui`, например `ui.Column`, `ui.Row`, `ui.Card`, `ui.Button`, `ui.Label`, `ui.Slider`, `ui.Table`, `ui.Tabs` и `ui.Pages`. Свойства виджетов можно менять во время работы приложения.

### Сборка C++-версии

В каталоге `native/` находятся скрипты сборки, которые проверяют инструменты, находят или загружают подходящую сборку Qt, запускают CMake и при необходимости подготавливают каталог `dist/`.

**Windows (PowerShell):**

```powershell
cd native
python build_windows.py
```

**Linux:**

```bash
cd native
python3 build_linux.py
```

Сборка с тестами:

```bash
python build_windows.py --tests
```

или:

```bash
python3 build_linux.py --tests
```

Полезные параметры скриптов:

| Параметр | Назначение |
|---|---|
| `--qt-dir PATH` | Явно указать каталог установленного Qt |
| `--qt-version VERSION` | Версия Qt для автоматической загрузки |
| `--no-download` | Не загружать Qt автоматически |
| `--tray-only` | Собрать только библиотеку трея, без Qt Quick |
| `--tests` | Собрать и запустить тесты |
| `--clean` | Удалить предыдущий CMake build-каталог |
| `--no-deploy` | Не создавать развёрнутый каталог `dist/` |
| `--check-only` | Проверить инструменты и зависимости без сборки |

Например, сборка только системного трея:

```bash
python build_windows.py --tray-only
```

Для Linux замените команду на `python3 build_linux.py --tray-only`.

### Примеры

В `examples/` и `native/examples/` находятся соответствующие Python- и C++-примеры:

- `demo` — окно и стандартные элементы интерфейса без написания собственной QML-страницы.
- `demo_qml` — использование собственной QML-страницы.
- `gallery` — галерея доступных компонентов.
- `tray_only` — приложение только с системным треем, без отдельного окна.
- `tray_window` — окно с треем и скрытием окна при закрытии.

### Потоки выполнения

Методы интерфейса и изменение виджетов должны вызываться из GUI-потока. Для передачи вызова из другого потока используйте `app.call_soon()` в Python или `App::callSoon()` в C++.

### Лицензия

Проект распространяется под лицензией **MIT**. См. файл [`LICENSE`](LICENSE).

---

## English

### About

**Uni_GUI** is a shared GUI wrapper designed to unify the appearance and behavior of applications in the UNI ecosystem. It provides Python and C++ implementations built on Qt 6. Both implementations use the same QML component library, `UniKit`, allowing applications written in different languages to share a consistent interface.

The wrapper provides common application infrastructure: window creation, control bars, settings, dialogs, notifications, system tray integration, file handling, and reusable UI components.

### Features

- **Unified application window:** title, subtitle, top and bottom bars, content area, and window controls.
- **Custom actions:** add buttons to the title bar and bottom bar and connect them to application callbacks.
- **Window controls:** resizing, minimizing, maximizing, fullscreen mode, always-on-top behavior, and configurable window features.
- **System tray:** custom icon, context menu, submenus, toggles, radio items, sliders, progress indicators, cards with buttons, and notifications.
- **Window and tray integration:** optionally hide the window to the system tray on close while keeping the application running.
- **Application settings:** switches and sliders with automatic persistence.
- **Dialogs and notifications:** confirmation dialogs, custom dialogs, and toast notifications, including error notifications.
- **File handling:** file, multiple-file, folder, and save-file pickers with file type filters.
- **Drag and drop / file opening:** callbacks for dropped files and paths passed to the application on launch or subsequent open requests.
- **Keyboard shortcuts:** bind key combinations to application actions.
- **Custom QML pages:** replace the default content area with a custom QML page and expose application objects to its context.
- **Reusable widgets:** layouts, cards, tabs and pages, buttons, input fields, switches, sliders, tables, lists, charts, progress indicators, and more.
- **UI animations:** control window animations and widget insertion/removal animations.
- **Graphics backend selection:** configure the Qt Quick rendering backend, including automatic selection and D3D11, D3D12, OpenGL, Vulkan, and Software options.
- **Platform-specific effects:** separate effects implementations for Windows and Linux.

### Architecture

The repository contains two API implementations and a shared QML component library:

| Directory | Purpose |
|---|---|
| `uniwindow/` | Python package |
| `uniwindow/qml/UniKit/` | Shared QML components and widgets |
| `native/include/uniwindow/` | Public C++ headers |
| `native/src/` | C++ library implementation |
| `native/examples/` | C++ examples |
| `native/tests/` | C++ tests |
| `examples/` | Python examples |

#### Python

The Python API provides `UniApp`, the `uniwindow.ui` widget set, and dedicated classes for the system tray, menus, settings, file picking, and window features.

The package uses PySide6. The `UniKit` QML components are included in the Python package.

#### C++

The C++ API is exposed through the `uni` and `uni::ui` namespaces. The build produces two libraries:

- `uniwindow::tray` — system tray and menus. Does not require Qt Quick or QML.
- `uniwindow::window` — the full application window and widgets. It uses `uniwindow::tray` and Qt Quick.

This split makes it possible to use tray functionality without adding the full window stack to an application.

### Requirements

**Python**
- Python 3.10 or newer.
- PySide6 6.11.1 (installed as a package dependency).
- Qt Quick / QML components are shipped with the package.

**C++**
- C++20.
- CMake 3.21 or newer.
- Qt 6.5 or newer.
- Window library: Qt Qml, Quick, and QuickControls2.
- Windows: Visual Studio / MSVC C++ toolchain and `windeployqt`.
- Linux: GCC or Clang and the required Qt graphics dependencies. A Qt build with the Wayland platform plugin is required for native Wayland sessions.

### Installing the Python package

From the repository root:

```bash
python -m pip install .
```

For editable/development installation:

```bash
python -m pip install -e .
```

Minimal example:

```python
from uniwindow import UniApp, ui

app = UniApp(
    "My Application",
    subtitle="Powered by Uni_GUI",
    size=(1000, 680),
)

app.title_button("info", "About", lambda: app.toast("Hello from Uni_GUI"))
app.bottom_button("fullscreen", "Toggle fullscreen", app.toggle_fullscreen)

app.set_widgets(
    ui.Column(
        ui.Label("Welcome", style="heading"),
        ui.Button("Show notification", lambda: app.toast("It works!")),
        spacing=12,
        padding=16,
    )
)

raise SystemExit(app.run())
```

### Python API overview

- `UniApp` — create and manage an application window.
- `app.title_button()` / `app.bottom_button()` — add buttons to the window bars.
- `app.section()`, `app.switch()`, `app.slider()`, `app.button()` — add settings controls.
- `app.set_widgets()` — set a tree of built-in widgets.
- `app.set_content()` — load a custom QML page.
- `app.tray()` — create a system tray icon and menu.
- `app.toast()` / `app.confirm()` / `app.dialog()` — show notifications and dialogs.
- `app.pick_file()`, `app.pick_files()`, `app.pick_folder()`, `app.pick_save()` — open file and folder pickers.
- `app.on_drop()` / `app.on_open()` — handle files passed to the application.
- `app.shortcut()` — register a keyboard shortcut.
- `app.call_soon()` — schedule a callback on the GUI thread.

Widgets are available through `uniwindow.ui`, including `ui.Column`, `ui.Row`, `ui.Card`, `ui.Button`, `ui.Label`, `ui.Slider`, `ui.Table`, `ui.Tabs`, and `ui.Pages`. Widget properties can be updated while the application is running.

### Building the C++ version

Build scripts are provided in `native/`. They check the toolchain, locate or download a suitable Qt installation, invoke CMake, and optionally prepare a deployable `dist/` directory.

**Windows (PowerShell):**

```powershell
cd native
python build_windows.py
```

**Linux:**

```bash
cd native
python3 build_linux.py
```

Build and run tests:

```bash
python build_windows.py --tests
```

or:

```bash
python3 build_linux.py --tests
```

Useful build options:

| Option | Description |
|---|---|
| `--qt-dir PATH` | Explicit path to a Qt installation |
| `--qt-version VERSION` | Qt version to download when bootstrapping |
| `--no-download` | Do not download Qt automatically |
| `--tray-only` | Build only the tray library, without Qt Quick |
| `--tests` | Build and run tests |
| `--clean` | Remove the previous CMake build directory |
| `--no-deploy` | Skip creation of the deployable `dist/` directory |
| `--check-only` | Check the toolchain and dependencies without building |

To build only the tray library:

```bash
python build_windows.py --tray-only
```

On Linux, use `python3 build_linux.py --tray-only`.

### Examples

Matching Python and C++ examples are available in `examples/` and `native/examples/`:

- `demo` — a standard application window without writing a custom QML page.
- `demo_qml` — an application using a custom QML page.
- `gallery` — a gallery of available UI components.
- `tray_only` — a tray-only application with no separate window.
- `tray_window` — an application window integrated with the system tray.

### Threading

UI methods and widget updates must be performed on the GUI thread. To schedule work from another thread, use `app.call_soon()` in Python or `App::callSoon()` in C++.

### License

This project is licensed under the **MIT License**. See [`LICENSE`](LICENSE).

## Свой интерфейс внутри оболочки

| Python / C++ | Назначение |
|---|---|
| `set_content(qml, bleed=True)` / `setContent(qml, context, true)` | страница без боковых и нижнего полей |
| `parent: Theme.overlayLayer` (QML) | панели и диалоги на всё окно |
| `uni.overlayState(blocked, modal)` (QML) | сообщить оболочке, что открыта своя панель или диалог |
| `uni.setHeader / setStatus / setCover`, сигнал `uni.escaped` (QML) | заголовок, индикатор, фон, Esc |
| `set_settings_content(qml, width=…)` / `setSettingsContent` | свой блок в панели настроек; `replace=True` заменяет им стандартные пункты. `Theme.crossfade(fn, animate)` — плавный переход при смене вида |
| `set_strings({...})` / `setStrings` | перевод и свои подписи; `hint:<ключ>` — подсказки |
| `view`, `set_view`, `on_view` / `view`, `setView`, `onView` | «Вид окна» из кода, синхронизация со своим хранилищем |
| `claim_instance(args)` / `claimInstance` | проверка второго экземпляра до `run()` |
| `run(args=[...], relaunch=[...])` | программе со своими ключами командной строки |
