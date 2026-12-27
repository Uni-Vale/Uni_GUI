// Своя QML-страница внутри общей оболочки.
#include <QObject>
#include <uniwindow/app.h>

class Counter : public QObject {
    Q_OBJECT
    Q_PROPERTY(int value READ value NOTIFY changed)
public:
    int value() const { return value_; }
    Q_INVOKABLE void add() {
        ++value_;
        Q_EMIT changed();
    }
Q_SIGNALS:
    void changed();
private:
    int value_ = 0;
};

int main(int argc, char** argv) {
    Counter counter;                       // должен жить дольше окна
    uni::App app(argc, argv, {.title = "Uni QML"});
    app.setContent("qrc:/demo/Page.qml", {{"counter", &counter}});
    return app.run();
}

#include "demo_qml.moc"
