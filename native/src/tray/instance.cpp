#include "uniwindow/instance.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocalSocket>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include "uniwindow/common.h"

namespace uni {

namespace {
QString userName() {       // тот же порядок, что у getpass.getuser() в Python
    for (const char* name : {"LOGNAME", "USER", "LNAME", "USERNAME"}) {
        const QString value = qEnvironmentVariable(name);
        if (!value.isEmpty()) return value;
    }
    return QStringLiteral("user");
}
constexpr qint64 kMaxLine = 1 << 20;   // защита от бесконечной строки
}  // namespace

QStringList launchArguments() {
    QStringList args = QCoreApplication::arguments().mid(1);
    for (QString& arg : args) {
        const QFileInfo info(arg);
        if (!arg.isEmpty() && info.exists()) arg = info.absoluteFilePath();
    }
    return args;
}

SingleInstance::SingleInstance(const QString& appId, const QString& folder)
    : name_(appId + QLatin1Char('-') +
            QString::fromLatin1(QCryptographicHash::hash(userName().toUtf8(), QCryptographicHash::Sha1)
                                    .toHex().left(8))),
      lock_(folder + QStringLiteral("/ui.lock")) {
    lock_.setStaleLockTime(30000);
}

SingleInstance::~SingleInstance() { release(); }

bool SingleInstance::acquire() { return lock_.tryLock(0); }

bool SingleInstance::send(const QStringList& args) const {
#ifdef Q_OS_WIN
    AllowSetForegroundWindow(ASFW_ANY);     // первый экземпляр может выйти на передний план
#endif
    const QByteArray line = QJsonDocument(QJsonArray::fromStringList(args)).toJson(QJsonDocument::Compact) + '\n';
    for (int attempt = 0; attempt < 15; ++attempt) {     // первый экземпляр может ещё запускаться
        QLocalSocket socket;
        socket.connectToServer(name_);
        if (socket.waitForConnected(200)) {
            socket.write(line);
            socket.waitForBytesWritten(500);
            socket.disconnectFromServer();
            if (socket.state() != QLocalSocket::UnconnectedState) socket.waitForDisconnected(500);
            return true;
        }
    }
    return false;
}

void SingleInstance::listen(std::function<void(const QStringList&)> onArgs) {
    QLocalServer::removeServer(name_);
    server_ = std::make_unique<QLocalServer>();
    server_->setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer* server = server_.get();
    QObject::connect(server, &QLocalServer::newConnection, server, [server, onArgs] {
        while (QLocalSocket* socket = server->nextPendingConnection()) {
            const auto read = [socket, onArgs] {
                while (socket->canReadLine()) {
                    const QJsonDocument doc = QJsonDocument::fromJson(socket->readLine());
                    if (!doc.isArray()) continue;
                    QStringList args;
                    for (const auto& item : doc.array()) args << item.toString();
                    safeCall(onArgs, args);
                }
                if (socket->bytesAvailable() > kMaxLine) socket->abort();
            };
            QObject::connect(socket, &QLocalSocket::readyRead, socket, read);
            QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            read();
        }
    });
    if (!server->listen(name_)) qWarning().noquote() << "Cannot listen on" << name_ << server->errorString();
}

void SingleInstance::release() {
    if (server_) {
        server_->close();
        server_.reset();
    }
    if (lock_.isLocked()) lock_.unlock();
}

}  // namespace uni
