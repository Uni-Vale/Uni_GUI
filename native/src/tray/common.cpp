#include "uniwindow/common.h"

#include <QRegularExpression>
#include <stdexcept>


namespace uni {

QApplication& ensureApp(int& argc, char** argv) {
    if (auto* existing = QCoreApplication::instance()) {
        if (auto* app = qobject_cast<QApplication*>(existing)) return *app;
        throw std::runtime_error("uniwindow needs a QApplication, but another application class already exists");
    }
    // Живёт до конца процесса: виджеты меню и значок не должны пережить приложение.
    static QApplication* app = new QApplication(argc, argv);
    return *app;
}

QString defaultAppId(const QString& title) {
    static const QRegularExpression spaces(QStringLiteral("\\s+"));
    const QString id = title.toLower().split(spaces, Qt::SkipEmptyParts).join(QLatin1Char('-'));
    return id.isEmpty() ? QStringLiteral("uniwindow") : id;
}

}  // namespace uni
