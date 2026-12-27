#pragma once
// JSON-настройки: атомарная запись, битый файл -> значения по умолчанию.
// Формат и расположение те же, что в Python-версии.
#include <QJsonObject>
#include <QString>
#include <QVariant>

namespace uni {

// %APPDATA%\<appId> или ~/.config/<appId>; создаётся при обращении.
QString configDir(const QString& appId);

class Settings {
public:
    explicit Settings(const QString& path);
    // Сохранённое значение берётся, только если его тип подходит значению по умолчанию.
    QVariant get(const QString& group, const QString& key, const QVariant& fallback) const;
    void set(const QString& group, const QString& key, const QVariant& value);
    bool save() const;
    const QString& path() const { return path_; }

private:
    QString path_;
    QJsonObject data_;
};

}  // namespace uni
