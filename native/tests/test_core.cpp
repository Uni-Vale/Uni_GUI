// Проверки без окна на экране (QT_QPA_PLATFORM=offscreen).
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
#include <stdexcept>

#include "bridge.h"
#include "graphics.h"
#include "uniwindow/features.h"
#include "uniwindow/files.h"
#include "uniwindow/settings.h"
#include "uniwindow/tray.h"
#include "uniwindow/ui.h"

class CoreTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void settingsRoundTripAndTypes() {
        QTemporaryDir dir;
        const QString path = dir.filePath("settings.json");
        {
            uni::Settings s(path);
            s.set("user", "flag", true);
            s.set("user", "volume", 0.5);
            QVERIFY(s.save());
        }
        uni::Settings s(path);
        QCOMPARE(s.get("user", "flag", false).toBool(), true);
        QCOMPARE(s.get("user", "volume", 0.8).toDouble(), 0.5);
        QCOMPARE(s.get("user", "flag", "text").toString(), "text");   // тип не тот
        QCOMPARE(s.get("user", "missing", 7).toInt(), 7);
    }
    void brokenSettingsFallBack() {
        QTemporaryDir dir;
        QFile file(dir.filePath("settings.json"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{ not json");
        file.close();
        QCOMPARE(uni::Settings(file.fileName()).get("user", "x", 3).toInt(), 3);
    }
    void features() {
        uni::WindowFeatures f;
        QVERIFY(f.canMaximize());
        f.set("resizable_height", false);
        QVERIFY(f.resizable());
        QVERIFY(!f.canMaximize());
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, f.get("nope"));
    }
    void filters() {
        const QVariantList out = uni::filtersFrom({{"", {"*.PNG", ".jpg"}}, {"Все", {"*"}}});
        const QVariantMap images = out.at(0).toMap(), any = out.at(1).toMap();
        QCOMPARE(images["exts"].toStringList(), (QStringList{".png", ".jpg"}));
        QCOMPARE(images["images"].toBool(), true);
        QCOMPARE(images["ext"].toString(), "png");
        QVERIFY(any["exts"].toStringList().isEmpty());
    }
    void backendChain() {
        QCOMPARE(uni::gfx::buildChain("auto", false, {}), (QStringList{"opengl", "vulkan", "software"}));
        QCOMPARE(uni::gfx::buildChain("software", false, {}), (QStringList{"software"}));
        QCOMPARE(uni::gfx::buildChain("auto", true, {}).first(), "d3d11");
    }
    void directoryListing() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkdir("folder"));
        for (const char* name : {"b.png", "a.txt", ".hidden"}) {
            QFile file(dir.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        uni::FileBrowser browser;
        const auto names = [&](const QVariantList& exts) {
            QStringList out;
            for (const QVariant& e : browser.listing(dir.path(), exts, false, "name", false)["entries"].toList())
                out << e.toMap()["name"].toString();
            return out;
        };
#ifndef Q_OS_WIN
        QCOMPARE(names({}), (QStringList{"folder", "a.txt", "b.png"}));
#endif
        QCOMPARE(names({".png"}), (QStringList{"folder", "b.png"}));
    }
    void tableSortCycle() {
        uni::ui::Table table({"n"}, {{10}, {2}, {33}});
        const auto order = [&] {
            QList<int> out;
            for (const QVariant& i : table.get("order").toList()) out << i.toInt();
            return out;
        };
        table.toggleSort(0);
        QCOMPARE(order(), (QList<int>{1, 0, 2}));
        table.toggleSort(0);
        QCOMPARE(order(), (QList<int>{2, 0, 1}));
        table.toggleSort(0);
        QCOMPARE(order(), (QList<int>{0, 1, 2}));
    }
    void trayMenu() {
        uni::Menu menu;
        int fired = 0;
        bool state = false;
        menu.action("a", [&] { ++fired; })->trigger();
        auto* toggle = menu.toggle("t", false, [&](bool v) { state = v; });
        toggle->trigger();
        auto* radio = menu.radio({"x", "y"}, 0);
        radio->choose(1);
        auto* progress = menu.progress("p", 0.4);
        progress->setValue(2.0);
        QCOMPARE(fired, 1);
        QVERIFY(state && toggle->value());
        QCOMPARE(radio->value(), 1);
        QCOMPARE(progress->value().value(), 1.0);
    }
};

QTEST_MAIN(CoreTest)
#include "test_core.moc"
