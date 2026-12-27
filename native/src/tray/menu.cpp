#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QVBoxLayout>
#include <algorithm>

#include "uniwindow/tray.h"

namespace uni {

namespace {

const char* kStyle = R"(
QMenu { background: #181D27; border: 1px solid #2E3647; border-radius: 12px; padding: 6px; }
QMenu::item { color: #F4F7FC; padding: 7px 26px 7px 12px; border-radius: 8px; margin: 1px 2px; }
QMenu::icon { padding-left: 8px; }
QMenu::item:selected { background: #2A3345; }
QMenu::item:disabled { color: #6E7A8E; background: transparent; }
QMenu::separator { height: 1px; background: #2A3242; margin: 5px 8px; }
QMenu QLabel { background: transparent; color: #F4F7FC; }
QMenu QLabel#muted { color: #8A95A8; font-size: 10px; }
QMenu QLabel#header { color: #6E7A8E; font-size: 10px; font-weight: 600; padding: 4px 12px 2px 12px; }
QMenu QLabel#title { font-size: 14px; font-weight: 600; }
QMenu QLabel#subtitle { color: #A9B3C4; font-size: 12px; }
QMenu QToolButton { background: #242B3A; border: none; border-radius: 10px; }
QMenu QToolButton:hover { background: #323C50; }
QMenu QToolButton:pressed { background: #3B4760; }
QMenu QToolButton:disabled { background: #1D2330; }
QMenu QProgressBar { background: #2B3445; border: none; border-radius: 3px; max-height: 6px; min-height: 6px; }
QMenu QProgressBar::chunk { background: #FFB45E; border-radius: 3px; }
QMenu QSlider::groove:horizontal { height: 4px; background: #2B3445; border-radius: 2px; }
QMenu QSlider::sub-page:horizontal { background: #FFB45E; border-radius: 2px; }
QMenu QSlider::handle:horizontal { width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; background: #FFD39A; }
)";

QPixmap blank() {
    QPixmap pixmap(64, 64);
    pixmap.fill(Qt::transparent);
    return pixmap;
}

// Ряд кнопок-значков.
QWidget* buttonRow(const QList<ButtonSpec>& specs, QList<QToolButton*>& out) {
    auto* row = new QWidget;
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    layout->addStretch(1);
    for (const ButtonSpec& spec : specs) {
        auto* button = new QToolButton;
        button->setIcon(spec.icon.icon());
        button->setIconSize(QSize(20, 20));
        button->setFixedSize(40, 32);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(spec.tooltip);
        QObject::connect(button, &QToolButton::clicked, button, [fn = spec.callback] { safeCall(fn); });
        layout->addWidget(button);
        out.append(button);
    }
    layout->addStretch(1);
    return row;
}

}  // namespace

// ------------------------------------------------------------------ пункты меню
MenuItem::MenuItem(Menu* menu, QList<QAction*> actions) : QObject(menu), menu_(menu), actions_(std::move(actions)) {}

QString MenuItem::text() const { return actions_.first()->text(); }
void MenuItem::setText(const QString& value) { actions_.first()->setText(value); }
bool MenuItem::enabled() const { return actions_.first()->isEnabled(); }

void MenuItem::setEnabled(bool value) {
    for (QAction* action : actions_) action->setEnabled(value);
}

void MenuItem::setVisible(bool value) {
    visible_ = value;
    for (QAction* action : actions_) action->setVisible(value);
}

void MenuItem::remove() { menu_->drop(this); }

MenuAction::MenuAction(Menu* menu, QAction* action, std::function<void()> fn, const IconSource& icon)
    : MenuItem(menu, {action}), callback(std::move(fn)) {
    setIcon(icon);
    connect(action, &QAction::triggered, this, [this] { trigger(); });
}

void MenuAction::setIcon(const IconSource& icon) { actions_.first()->setIcon(icon.icon()); }

void MenuAction::trigger() {
    if (enabled()) safeCall(callback);
}

MenuToggle::MenuToggle(Menu* menu, QAction* action, bool value, std::function<void(bool)> fn)
    : MenuItem(menu, {action}), onChange(std::move(fn)), value_(value) {
    setValue(value);
    connect(action, &QAction::triggered, this, [this] { trigger(); });
}

void MenuToggle::setValue(bool value) {
    value_ = value;
    actions_.first()->setIcon(QIcon(value ? glyphs::glyph(QStringLiteral("check"), glyphs::accent) : blank()));
}

void MenuToggle::trigger() {
    if (!enabled()) return;
    setValue(!value_);
    safeCall(onChange, value_);
}

MenuRadio::MenuRadio(Menu* menu, QList<QAction*> actions, int value, std::function<void(int)> fn)
    : MenuItem(menu, std::move(actions)), onChange(std::move(fn)) {
    setValue(value);
    for (int i = 0; i < actions_.size(); ++i)
        connect(actions_[i], &QAction::triggered, this, [this, i] { choose(i); });
}

void MenuRadio::setValue(int value) {
    value_ = value;
    for (int i = 0; i < actions_.size(); ++i)
        actions_[i]->setIcon(QIcon(i == value ? glyphs::glyph(QStringLiteral("dot"), glyphs::accent) : blank()));
}

void MenuRadio::choose(int index) {
    if (index == value_) return;
    setValue(index);
    safeCall(onChange, index);
}

Submenu::Submenu(Menu* menu, Menu* child) : MenuItem(menu, {child->qmenu()->menuAction()}), child_(child) {
    child->setParent(this);
}

MenuHeader::MenuHeader(Menu* menu, QWidgetAction* action, QLabel* label) : MenuItem(menu, {action}), label_(label) {}
QString MenuHeader::text() const { return label_->text(); }
void MenuHeader::setText(const QString& value) {
    label_->setText(value);
    actions_.first()->setText(value);      // панели, рисующие меню сами, видят только это
}

MenuSlider::MenuSlider(Menu* menu, QWidgetAction* action, const QString& text, double value, double minimum,
                       double maximum, const SliderOptions& options, std::function<void(double)> fn)
    : MenuItem(menu, {action}), onChange(std::move(fn)), minimum_(minimum),
      step_(options.step > 0 ? options.step : 0.01), decimals_(options.decimals), suffix_(options.suffix) {
    auto* body = new QWidget;
    body->setMinimumWidth(230);
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(14, 4, 14, 6);
    auto* head = new QHBoxLayout;
    label_ = new QLabel(text);
    number_ = new QLabel;
    number_->setObjectName(QStringLiteral("muted"));
    head->addWidget(label_);
    head->addStretch(1);
    head->addWidget(number_);
    layout->addLayout(head);
    bar_ = new QSlider(Qt::Horizontal);
    bar_->setRange(0, std::max(1, int(qRound((maximum - minimum) / step_))));
    layout->addWidget(bar_);
    action->setDefaultWidget(body);
    setValue(value);
    connect(bar_, &QSlider::valueChanged, this, [this] {
        show();
        safeCall(onChange, this->value());
    });
}

void MenuSlider::show() {
    const QString number = QString::number(value(), 'f', decimals_) + suffix_;
    number_->setText(number);
    actions_.first()->setText(label_->text() + QStringLiteral(": ") + number);
}

QString MenuSlider::text() const { return label_->text(); }
void MenuSlider::setText(const QString& value) {
    label_->setText(value);
    show();
}
double MenuSlider::value() const { return minimum_ + bar_->value() * step_; }

void MenuSlider::setValue(double value) {
    const QSignalBlocker blocker(bar_);
    bar_->setValue(int(qRound((value - minimum_) / step_)));
    show();
}

MenuProgress::MenuProgress(Menu* menu, QWidgetAction* action, const QString& text, std::optional<double> value)
    : MenuItem(menu, {action}) {
    auto* body = new QWidget;
    body->setMinimumWidth(230);
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(14, 4, 14, 8);
    label_ = new QLabel;
    bar_ = new QProgressBar;
    bar_->setTextVisible(false);
    layout->addWidget(label_);
    layout->addWidget(bar_);
    action->setDefaultWidget(body);
    setText(text);
    setValue(value);
}

QString MenuProgress::text() const { return label_->text(); }

void MenuProgress::setText(const QString& value) {
    label_->setText(value);
    label_->setVisible(!value.isEmpty());
    actions_.first()->setText(value);
}

std::optional<double> MenuProgress::value() const {
    if (bar_->maximum() == 0) return std::nullopt;
    return bar_->value() / 1000.0;
}

void MenuProgress::setValue(std::optional<double> value) {
    bar_->setRange(0, value ? 1000 : 0);
    if (value) bar_->setValue(int(qRound(std::clamp(*value, 0.0, 1.0) * 1000)));
}

MenuButtonRow::MenuButtonRow(Menu* menu, QWidgetAction* action, const QList<ButtonSpec>& specs)
    : MenuItem(menu, {action}) {
    QWidget* row = buttonRow(specs, buttons_);
    row->setContentsMargins(10, 4, 10, 4);
    action->setDefaultWidget(row);
}

void MenuButtonRow::setButtonIcon(int index, const IconSource& icon) {
    if (index >= 0 && index < buttons_.size()) buttons_[index]->setIcon(icon.icon());
}

MenuCard::MenuCard(Menu* menu, QWidgetAction* action, const QString& title, const QString& subtitle,
                   const CardOptions& options)
    : MenuItem(menu, {action}) {
    auto* body = new QWidget;
    body->setFixedWidth(272);
    auto* root = new QVBoxLayout(body);
    root->setContentsMargins(10, 8, 10, 6);
    root->setSpacing(8);
    auto* head = new QHBoxLayout;
    head->setSpacing(10);
    auto* texts = new QVBoxLayout;
    texts->setSpacing(2);
    auto makeLabel = [texts](const char* name) {
        auto* label = new QLabel;
        label->setObjectName(QLatin1String(name));
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        texts->addWidget(label);
        return label;
    };
    caption_ = makeLabel("muted");
    title_ = makeLabel("title");
    subtitle_ = makeLabel("subtitle");
    texts->addStretch(1);
    head->addLayout(texts, 1);
    cover_ = new QLabel;
    cover_->setFixedSize(64, 64);
    head->addWidget(cover_, 0, Qt::AlignTop);
    root->addLayout(head);
    QWidget* row = buttonRow(options.buttons, buttons_);
    root->addWidget(row);
    row->setVisible(!buttons_.isEmpty());
    action->setDefaultWidget(body);
    update({title, subtitle, options.caption, std::nullopt});
    coverSource_ = options.cover;
    paint();
}

void MenuCard::update(const CardUpdate& values) {
    const std::pair<const std::optional<QString>&, QLabel*> pairs[] = {
        {values.title, title_}, {values.subtitle, subtitle_}, {values.caption, caption_}};
    for (const auto& [value, label] : pairs) {
        if (!value) continue;
        label->setText(*value);
        label->setVisible(!value->isEmpty());
    }
    actions_.first()->setText(subtitle_->text().isEmpty() ? title_->text()
                                                          : title_->text() + QStringLiteral(" - ") + subtitle_->text());
    if (values.cover && !values.cover->sameAs(coverSource_)) {
        coverSource_ = *values.cover;
        paint();
    }
}

void MenuCard::setButtonIcon(int index, const IconSource& icon) {
    if (index >= 0 && index < buttons_.size()) buttons_[index]->setIcon(icon.icon());
}

QString MenuCard::text() const { return title_->text(); }
void MenuCard::setText(const QString& value) { update({value, {}, {}, {}}); }

void MenuCard::paint() {
    QPixmap pixmap = coverSource_.isEmpty() ? QPixmap() : coverSource_.pixmap();
    cover_->setVisible(!pixmap.isNull());
    if (pixmap.isNull()) return;
    qreal ratio = 1.0;
    for (QScreen* screen : QGuiApplication::screens()) ratio = std::max(ratio, screen->devicePixelRatio());
    const int px = int(qRound(64 * ratio));
    pixmap = pixmap.scaled(px, px, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPixmap out(px, px);
    out.fill(Qt::transparent);
    {
        QPainter painter(&out);
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(0, 0, px, px), 8 * ratio, 8 * ratio);
        painter.setClipPath(clip);
        painter.drawPixmap((px - pixmap.width()) / 2, (px - pixmap.height()) / 2, pixmap);
    }
    out.setDevicePixelRatio(ratio);
    cover_->setPixmap(out);
}

MenuWidget::MenuWidget(Menu* menu, QWidgetAction* action, QWidget* widget)
    : MenuItem(menu, {action}), widget_(widget) {
    action->setDefaultWidget(widget);
}

// ------------------------------------------------------------------------- меню
Menu::Menu(QWidget* parentWidget, QObject* parent) : QObject(parent), qmenu_(new QMenu(parentWidget)) {
    ownsMenu_ = parentWidget == nullptr;
    qmenu_->setStyleSheet(QString::fromLatin1(kStyle));
#ifdef Q_OS_WIN
    // без этого у скруглённого меню чёрные углы и чужая тень
    qmenu_->setWindowFlags(qmenu_->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    qmenu_->setAttribute(Qt::WA_TranslucentBackground, true);
#endif
    qmenu_->installEventFilter(this);
}

Menu::~Menu() {
    if (ownsMenu_) delete qmenu_.data();
}

bool Menu::eventFilter(QObject* watched, QEvent* event) {
    if (watched == qmenu_ && event->type() == QEvent::MouseButtonRelease) {
        QAction* action = qmenu_->actionAt(static_cast<QMouseEvent*>(event)->position().toPoint());
        if (action && action->isEnabled()) {
            for (MenuItem* item : items_) {
                if (!item->actions_.contains(action)) continue;
                if (qobject_cast<MenuToggle*>(item) || qobject_cast<MenuRadio*>(item)) {
                    action->trigger();
                    return true;                       // не даём меню закрыться
                }
            }
        }
    }
    return QObject::eventFilter(watched, event);
}

template <class T>
T* Menu::insert(T* item, MenuItem* before) {
    if (!before) before = footer_;
    QAction* anchor = before ? before->actions_.first() : nullptr;
    for (QAction* action : static_cast<MenuItem*>(item)->actions_) qmenu_->insertAction(anchor, action);
    items_.insert(before ? items_.indexOf(before) : items_.size(), item);
    return item;
}

void Menu::drop(MenuItem* item) {
    if (!items_.removeOne(item)) return;
    if (item == footer_) footer_ = nullptr;
    auto* sub = qobject_cast<Submenu*>(item);
    for (QAction* action : item->actions_) {
        qmenu_->removeAction(action);
        if (sub) sub->menu()->qmenu()->deleteLater();
        else action->deleteLater();
    }
    item->deleteLater();                  // пункт мог убрать сам себя из обработчика
}

void Menu::clear() {
    for (MenuItem* item : QList<MenuItem*>(items_))
        if (item != footer_) drop(item);
}

MenuAction* Menu::action(const QString& text, std::function<void()> callback, const ActionOptions& options) {
    auto* action = new QAction(options.shortcut.isEmpty() ? text : text + QLatin1Char('\t') + options.shortcut,
                               qmenu_);
    action->setIconVisibleInMenu(true);
    auto* item = new MenuAction(this, action, std::move(callback), options.icon);
    item->setEnabled(options.enabled);
    insert(item, options.before);
    if (options.isDefault) qmenu_->setDefaultAction(action);
    return item;
}

MenuToggle* Menu::toggle(const QString& text, bool value, std::function<void(bool)> onChange, MenuItem* before) {
    return insert(new MenuToggle(this, new QAction(text, qmenu_), value, std::move(onChange)), before);
}

MenuRadio* Menu::radio(const QStringList& options, int value, std::function<void(int)> onChange, MenuItem* before) {
    QList<QAction*> actions;
    for (const QString& text : options) actions << new QAction(text, qmenu_);
    return insert(new MenuRadio(this, actions, value, std::move(onChange)), before);
}

Submenu* Menu::submenu(const QString& text, const IconSource& icon, MenuItem* before) {
    auto* child = new Menu(qmenu_);
    child->qmenu()->setTitle(text);
    child->qmenu()->setIcon(icon.icon());
    return insert(new Submenu(this, child), before);
}

MenuItem* Menu::separator(MenuItem* before) {
    auto* action = new QAction(qmenu_);
    action->setSeparator(true);
    return insert(new MenuItem(this, {action}), before);
}

MenuHeader* Menu::header(const QString& text, MenuItem* before) {
    auto* action = new QWidgetAction(qmenu_);
    auto* label = new QLabel(text);
    label->setObjectName(QStringLiteral("header"));
    action->setDefaultWidget(label);
    action->setText(text);
    action->setEnabled(false);
    return insert(new MenuHeader(this, action, label), before);
}

MenuSlider* Menu::slider(const QString& text, double value, double minimum, double maximum,
                         std::function<void(double)> onChange, const SliderOptions& options) {
    return insert(new MenuSlider(this, new QWidgetAction(qmenu_), text, value, minimum, maximum, options,
                                 std::move(onChange)), options.before);
}

MenuProgress* Menu::progress(const QString& text, std::optional<double> value, MenuItem* before) {
    return insert(new MenuProgress(this, new QWidgetAction(qmenu_), text, value), before);
}

MenuButtonRow* Menu::buttons(const QList<ButtonSpec>& specs, MenuItem* before) {
    return insert(new MenuButtonRow(this, new QWidgetAction(qmenu_), specs), before);
}

MenuCard* Menu::card(const QString& title, const QString& subtitle, const CardOptions& options) {
    return insert(new MenuCard(this, new QWidgetAction(qmenu_), title, subtitle, options), options.before);
}

MenuWidget* Menu::widget(QWidget* widget, MenuItem* before) {
    return insert(new MenuWidget(this, new QWidgetAction(qmenu_), widget), before);
}

}  // namespace uni
