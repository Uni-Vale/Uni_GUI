#pragma once
// Один экземпляр программы: второй запуск передаёт аргументы первому и выходит.
#include <QLocalServer>
#include <QLockFile>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>

namespace uni {

class SingleInstance {
public:
    SingleInstance(const QString& appId, const QString& folder);
    ~SingleInstance();
    bool acquire();
    bool send(const QStringList& args) const;
    void listen(std::function<void(const QStringList&)> onArgs);
    void release();
    const QString& serverName() const { return name_; }

private:
    QString name_;
    QLockFile lock_;
    std::unique_ptr<QLocalServer> server_;
};

// Аргументы командной строки без имени программы; существующие пути - абсолютные.
QStringList launchArguments();

}  // namespace uni
