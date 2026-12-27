#pragma once
// Общие мелочи: QApplication процесса и безопасный вызов пользовательских обработчиков.
#include <QApplication>
#include <QDebug>
#include <QString>
#include <exception>
#include <functional>
#include <utility>

namespace uni {

// QApplication процесса: существующий или новый. argc должен жить дольше приложения.
QApplication& ensureApp(int& argc, char** argv);

// Идентификатор по умолчанию: "Uni Demo" -> "uni-demo".
QString defaultAppId(const QString& title);

// Исключение в обработчике не должно ломать окно. Функция копируется:
// обработчик вправе заменить или удалить сам себя.
template <class... A, class... B>
void safeCall(std::function<void(A...)> callback, B&&... args) {
    if (!callback) return;
    try {
        callback(std::forward<B>(args)...);
    } catch (const std::exception& error) {
        qCritical("Callback failed: %s", error.what());
    } catch (...) {
        qCritical("Callback failed: unknown exception");
    }
}

}  // namespace uni
