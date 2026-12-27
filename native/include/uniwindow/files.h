#pragma once
// Выбор файлов и папок: результат и запрос.
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <functional>
#include <memory>
#include <optional>

namespace uni {

// reason: accepted | close_button | cancel_button | escape | outside_click |
//         replaced | window_closed | programmatic
struct PickResult {
    QStringList paths;
    QString reason = QStringLiteral("accepted");
    QString typeLabel;                                   // выбранный фильтр / формат

    bool cancelled() const { return reason != QLatin1String("accepted"); }
    QString path() const { return paths.value(0); }
    explicit operator bool() const { return !cancelled(); }
};

// Открытый диалог. Результат: then(fn) - без блокировки, wait() - дождаться.
class PickRequest : public std::enable_shared_from_this<PickRequest> {
public:
    PickRequest(int id, const QString& mode) : id_(id), mode_(mode) {}
    int id() const { return id_; }
    const QString& mode() const { return mode_; }
    bool done() const { return result_.has_value(); }
    const std::optional<PickResult>& result() const { return result_; }
    PickRequest& then(std::function<void(const PickResult&)> fn);
    PickResult wait();                                   // вложенный цикл событий; только GUI-поток
    void finish(const PickResult& result);

private:
    int id_;
    QString mode_;
    std::optional<PickResult> result_;
    QList<std::function<void(const PickResult&)>> callbacks_;
};

using PickHandle = std::shared_ptr<PickRequest>;

struct FileFilter {
    QString label;                                       // пусто - список расширений
    QStringList exts;                                    // {"png", "jpg"}; {"*"} - любые
};

// Пустой список - любые файлы.
QVariantList filtersFrom(const QList<FileFilter>& types);

}  // namespace uni
