#include "bridge.h"
#include "effects.h"

namespace uni {

void Item::commit(const QVariant& value) {
    if (kind == QLatin1String("button")) {
        safeCall(onChange, QVariant());
        return;
    }
    if (value != value_) {
        setValue(value);
        safeCall(onChange, value);
    }
}

bool Bridge::closeAllowed() {
    if (forceClose) return true;
    if (!featureSet.get("closable")) return false;
    if (hideToTray && hideToTray()) return false;
    if (!closeGuard) return true;
    try {
        return closeGuard();
    } catch (const std::exception& error) {
        qCritical("onClose failed: %s", error.what());
        return true;
    }
}

void Bridge::dialogAccepted() {
    auto callback = std::exchange(dialogCallback, {});
    safeCall(callback);
}

void Bridge::confirmAccepted() {
    auto callback = std::exchange(confirmCallback, {});
    safeCall(callback);
}

void Bridge::pickAccepted(int id, const QVariantList& paths, const QString& label) {
    if (!picker || picker->id() != id) return;
    QStringList out;
    for (const QVariant& path : paths) out << path.toString();
    safeCall(pickerDone, out, QStringLiteral("accepted"), label);
}

void Bridge::pickCancelled(int id, const QString& reason) {
    if (picker && picker->id() == id) safeCall(pickerDone, QStringList(), reason, QString());
}

void Bridge::setView(const QString& key, const QVariant& value) {
    if (!viewValues.contains(key) || viewValues.value(key) == value) return;
    viewValues.insert(key, value);
    Q_EMIT viewChanged();
    safeCall(onViewChanged, key, value);
}

void Bridge::overlayState(bool blocked, bool modal) {
    blocked = blocked || modal;
    if (blocked == overlayBlocked && modal == overlayModal) return;
    overlayBlocked = blocked;
    overlayModal = modal;
    Q_EMIT overlayChanged();
}

void Bridge::settingsStateChanged(bool open) {
    if (open == settingsOpen) return;
    settingsOpen = open;
    Q_EMIT settingsOpenChanged();
}

void Bridge::triggerShortcut(int index) {
    if (index >= 0 && index < shortcutCallbacks.size()) safeCall(shortcutCallbacks.at(index).second);
}

void Bridge::drop(const QVariantList& urls) {
    QStringList paths;
    for (const QVariant& item : urls) {
        const QUrl url = item.toUrl();
        if (url.isLocalFile()) paths << url.toLocalFile();
    }
    if (!paths.isEmpty()) safeCall(dropCallback, paths);
}

void Bridge::closeWindow() {
    if (window) window->close();
}

void Bridge::minimizeWindow() {
    if (!window || !featureSet.get("minimizable")) return;
    effects::ensureFrameStyle();
    window->showMinimized();
}

void Bridge::toggleMaximize() {
    if (!window) return;
    if (window->windowStates() & (Qt::WindowMaximized | Qt::WindowFullScreen)) window->showNormal();
    else if (featureSet.canMaximize()) window->showMaximized();
}

void Bridge::toggleFullScreen() {
    if (!window) return;
    if (window->windowStates() & Qt::WindowFullScreen) {
        if (wasMaximized_) window->showMaximized();
        else window->showNormal();
    } else if (featureSet.get("fullscreen")) {
        wasMaximized_ = window->windowStates() & Qt::WindowMaximized;
        window->setMaximumSize(QSize(16777215, 16777215));    // снять фиксацию оси
        window->showFullScreen();
    }
}

void Bridge::startMove() {
    if (window && featureSet.get("movable")) window->startSystemMove();
}

void Bridge::startResize(int edges) {
    int allowed = 0;
    if (featureSet.get("resizable_width")) allowed |= Qt::LeftEdge | Qt::RightEdge;
    if (featureSet.get("resizable_height")) allowed |= Qt::TopEdge | Qt::BottomEdge;
    if (window && (edges & allowed)) window->startSystemResize(Qt::Edges(edges & allowed));
}

}  // namespace uni
