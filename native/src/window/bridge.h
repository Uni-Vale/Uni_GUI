#pragma once
// Объекты, через которые QML-оболочка общается с C++. Имена свойств и слотов те же, что в Python.
#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QQuickWindow>
#include <QUrl>
#include <QVariant>
#include <QHash>
#include <QMutex>
#include <QCache>
#include <functional>

#include "uniwindow/app.h"

namespace uni {

// Строка панели настроек: section / switch / slider / button.
class Item : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString kind MEMBER kind CONSTANT)
    Q_PROPERTY(QString text MEMBER text CONSTANT)
    Q_PROPERTY(QString hint MEMBER hint CONSTANT)
    Q_PROPERTY(double minimum MEMBER minimum CONSTANT)
    Q_PROPERTY(double maximum MEMBER maximum CONSTANT)
    Q_PROPERTY(double step MEMBER step CONSTANT)
    Q_PROPERTY(int decimals MEMBER decimals CONSTANT)
    Q_PROPERTY(QVariant value READ value NOTIFY changed)
public:
    Item(const QString& kind, const QString& text, const QVariant& value, QObject* parent)
        : QObject(parent), kind(kind), text(text), value_(value) {}
    QString kind, text, hint;
    double minimum = 0.0, maximum = 1.0, step = 0.01;
    int decimals = 2;
    std::function<void(const QVariant&)> onChange;
    QVariant value() const { return value_; }
    void setValue(const QVariant& value) {
        if (value == value_) return;
        value_ = value;
        Q_EMIT changed();
    }
public Q_SLOTS:
    void commit(const QVariant& value);
Q_SIGNALS:
    void changed();
private:
    QVariant value_;
};

class Bridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap info MEMBER info CONSTANT)
    Q_PROPERTY(QVariantMap strings MEMBER strings NOTIFY stringsChanged)
    Q_PROPERTY(bool overlayBlocked MEMBER overlayBlocked NOTIFY overlayChanged)
    Q_PROPERTY(bool overlayModal MEMBER overlayModal NOTIFY overlayChanged)
    Q_PROPERTY(bool settingsOpen MEMBER settingsOpen NOTIFY settingsOpenChanged)
    Q_PROPERTY(QVariantMap view READ view NOTIFY viewChanged)
    Q_PROPERTY(QVariantMap ui READ ui NOTIFY stateChanged)
    Q_PROPERTY(QVariantList topActions READ topActions NOTIFY itemsChanged)
    Q_PROPERTY(QVariantList leftActions READ leftActions NOTIFY itemsChanged)
    Q_PROPERTY(QVariantList centerActions READ centerActions NOTIFY itemsChanged)
    Q_PROPERTY(QVariantList rightActions READ rightActions NOTIFY itemsChanged)
    Q_PROPERTY(QVariantList settingsItems READ settingsItems NOTIFY itemsChanged)
    Q_PROPERTY(QStringList shortcuts READ shortcuts NOTIFY itemsChanged)
    Q_PROPERTY(bool acceptsDrop READ acceptsDrop NOTIFY itemsChanged)
    Q_PROPERTY(bool widgetAnimations MEMBER widgetAnimations NOTIFY motionChanged)
    Q_PROPERTY(QObject* page READ page NOTIFY pageChanged)
    Q_PROPERTY(QObject* dialogNode READ dialogNode NOTIFY dialogRequested)
    Q_PROPERTY(QVariantMap dialogInfo MEMBER dialogInfo NOTIFY dialogRequested)
    Q_PROPERTY(QVariantMap features READ features NOTIFY featuresChanged)

public:
    using QObject::QObject;

    QVariantMap info, viewValues, state, dialogInfo, strings;
    bool overlayBlocked = false, overlayModal = false, settingsOpen = false;
    QList<Action*> top, left, center, right;
    QList<Item*> items;
    QList<QPair<QString, std::function<void()>>> shortcutCallbacks;
    std::function<void(const QStringList&)> dropCallback;
    std::function<void()> confirmCallback, dialogCallback;
    std::function<void(const QString&, const QVariant&)> onViewChanged;
    std::function<bool()> hideToTray, closeGuard;
    QPointer<QQuickWindow> window;
    ui::WidgetPtr pageNode, dialogBody;
    WindowFeatures featureSet;
    bool widgetAnimations = true;
    bool forceClose = false;
    PickHandle picker;
    std::function<void(const QStringList&, const QString&, const QString&)> pickerDone;

    QVariantMap view() const { return viewValues; }
    QVariantMap ui() const { return state; }
    QVariantList topActions() const { return objects(top); }
    QVariantList leftActions() const { return objects(left); }
    QVariantList centerActions() const { return objects(center); }
    QVariantList rightActions() const { return objects(right); }
    QVariantList settingsItems() const { return objects(items); }
    QStringList shortcuts() const {
        QStringList out;
        for (const auto& pair : shortcutCallbacks) out << pair.first;
        return out;
    }
    bool acceptsDrop() const { return static_cast<bool>(dropCallback); }
    QObject* page() const { return pageNode.get(); }
    QObject* dialogNode() const { return dialogBody.get(); }
    QVariantMap features() const { return featureSet.toMap(); }
    void setState(const QVariantMap& values) {
        for (auto it = values.begin(); it != values.end(); ++it) state.insert(it.key(), it.value());
        Q_EMIT stateChanged();
    }

public Q_SLOTS:
    bool closeAllowed();
    void dialogAccepted();
    void confirmAccepted();
    void pickAccepted(int id, const QVariantList& paths, const QString& label);
    void pickCancelled(int id, const QString& reason);
    void setView(const QString& key, const QVariant& value);
    void triggerShortcut(int index);
    void drop(const QVariantList& urls);
    void closeWindow();
    void minimizeWindow();
    void toggleMaximize();
    void toggleFullScreen();
    void startMove();
    void startResize(int edges);
    // своя страница и слой приложения
    void overlayState(bool blocked, bool modal);   // blocked - своя панель, modal - свой диалог
    void settingsStateChanged(bool open);
    void openSettings(bool open) { Q_EMIT settingsRequested(open); }
    void escape() { Q_EMIT escaped(); }
    void setHeader(const QString& text) { setStateValue("header", text); }
    void setStatus(const QString& color) { setStateValue("status", color); }
    void setCover(const QString& url) { setStateValue("cover", url); }

Q_SIGNALS:
    void stringsChanged();
    void overlayChanged();
    void settingsOpenChanged();
    void settingsRequested(bool open);
    void escaped();
    void viewChanged();
    void itemsChanged();
    void stateChanged();
    void toast(const QString& message, bool isError);
    void confirmRequested(const QString& title, const QString& message, const QString& ok, bool danger);
    void pageChanged();
    void featuresChanged();
    void motionChanged();
    void hideRequested();
    void showRequested();
    void pickRequested(const QVariantMap& options);
    void pickCancel(const QString& reason);
    void dialogRequested();

private:
    void setStateValue(const QString& key, const QString& value) {
        if (state.value(key).toString() != value) setState({{key, value}});
    }
    template <class T> static QVariantList objects(const QList<T*>& list) {
        QVariantList out;
        for (T* item : list) out << QVariant::fromValue(static_cast<QObject*>(item));
        return out;
    }
    bool wasMaximized_ = false;
};

// Чтение каталогов для UniBrowser.qml.
class FileBrowser : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    Q_INVOKABLE QVariantList places() const;
    Q_INVOKABLE QString parentOf(const QString& path) const;
    Q_INVOKABLE QString startFolder(const QString& preferred) const;
    Q_INVOKABLE QVariantMap listing(const QString& path, const QVariantList& exts, bool dirsOnly,
                                    const QString& sort, bool descending) const;
    Q_INVOKABLE QString checkWritable(const QString& folder) const;
    Q_INVOKABLE bool exists(const QString& path) const;
    Q_INVOKABLE QString join(const QString& folder, const QString& name) const;
};

// Миниатюры средствами Qt, с небольшим LRU-кэшем. Вызывается из потока загрузки QML.
class ThumbProvider : public QQuickImageProvider {
public:
    ThumbProvider() : QQuickImageProvider(QQuickImageProvider::Image), cache_(128) {}
    QImage requestImage(const QString& id, QSize* size, const QSize& requested) override;
private:
    QMutex mutex_;
    QCache<QString, QImage> cache_;
};

}  // namespace uni
