#include "uniwindow/settings.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <cmath>

namespace uni {

QString configDir(const QString& appId) {
#ifdef Q_OS_WIN
    QString base = qEnvironmentVariable("APPDATA");
    if (base.isEmpty()) base = QDir::homePath() + QStringLiteral("/AppData/Roaming");
#else
    QString base = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (base.isEmpty()) base = QDir::homePath() + QStringLiteral("/.config");
#endif
    QString path = QDir::cleanPath(base + QLatin1Char('/') + appId);
    if (!QDir().mkpath(path)) {
        path = QDir::cleanPath(QDir::tempPath() + QLatin1Char('/') + appId);
        QDir().mkpath(path);
    }
    return path;
}

Settings::Settings(const QString& path) : path_(path) {
    for (const char* group : {"view", "user", "window"}) data_.insert(QLatin1String(group), QJsonObject());
    QFile file(path);
    if (!file.exists()) return;
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning().noquote() << "Cannot read settings" << path;
        return;
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning().noquote() << "Cannot parse settings" << path << error.errorString();
        return;
    }
    const QJsonObject raw = doc.object();
    for (const QString& group : data_.keys())
        if (raw.value(group).isObject()) data_[group] = raw.value(group);
}

QVariant Settings::get(const QString& group, const QString& key, const QVariant& fallback) const {
    const QJsonValue value = data_.value(group).toObject().value(key);
    switch (fallback.metaType().id()) {
    case QMetaType::Bool:
        return value.isBool() ? QVariant(value.toBool()) : fallback;
    case QMetaType::Int:
    case QMetaType::LongLong:
        return value.isDouble() && std::isfinite(value.toDouble())
                   ? QVariant(static_cast<int>(value.toDouble())) : fallback;
    case QMetaType::Float:
    case QMetaType::Double:
        return value.isDouble() && std::isfinite(value.toDouble()) ? QVariant(value.toDouble()) : fallback;
    case QMetaType::QString:
        return value.isString() ? QVariant(value.toString()) : fallback;
    default:
        return value.isUndefined() ? fallback : value.toVariant();
    }
}

void Settings::set(const QString& group, const QString& key, const QVariant& value) {
    QJsonObject object = data_.value(group).toObject();
    object.insert(key, QJsonValue::fromVariant(value));
    data_.insert(group, object);
}

bool Settings::save() const {
    QSaveFile file(path_);
    const QByteArray bytes = QJsonDocument(data_).toJson(QJsonDocument::Indented);
    if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()) return true;
    qWarning().noquote() << "Cannot save settings to" << path_ << file.errorString();
    return false;
}

}  // namespace uni
