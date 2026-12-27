#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFileInfo>
#include <QImageReader>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <algorithm>

#include "bridge.h"

namespace uni {

namespace {
constexpr int kMaxEntries = 4000;
const QStringList kImageExts = {".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif", ".ico", ".svg", ".tif", ".tiff"};

QString norm(const QString& path) {
    return path.isEmpty() ? QString() : QDir::toNativeSeparators(QDir::cleanPath(path));
}
bool isImage(const QString& name) {
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    return dot > 0 && kImageExts.contains(name.mid(dot).toLower());
}
}  // namespace

PickRequest& PickRequest::then(std::function<void(const PickResult&)> fn) {
    if (done()) safeCall(std::move(fn), *result_);
    else callbacks_.append(std::move(fn));
    return *this;
}

PickResult PickRequest::wait() {
    const auto keep = shared_from_this();
    if (!done()) {
        QEventLoop loop;
        then([&loop](const PickResult&) { loop.quit(); });
        loop.exec();
    }
    if (!done()) {                                  // цикл прерван выходом из программы
        callbacks_.clear();                         // в списке ссылка на уже завершённый loop
        finish({{}, QStringLiteral("window_closed"), {}});
    }
    return *result_;
}

void PickRequest::finish(const PickResult& result) {
    if (done()) return;
    result_ = result;
    const auto callbacks = std::exchange(callbacks_, {});
    for (const auto& fn : callbacks) safeCall(fn, *result_);
}

QVariantList filtersFrom(const QList<FileFilter>& types) {
    QVariantList out;
    for (const FileFilter& type : types) {
        QStringList exts;
        bool any = false;
        for (const QString& raw : type.exts) {
            QString ext = raw.toLower();
            while (ext.startsWith(QLatin1Char('*'))) ext.remove(0, 1);
            while (ext.startsWith(QLatin1Char('.'))) ext.remove(0, 1);
            if (ext.isEmpty()) any = true;
            else exts << QLatin1Char('.') + ext;
        }
        if (any) exts.clear();
        const bool images = !exts.isEmpty() && std::all_of(exts.begin(), exts.end(),
            [](const QString& e) { return kImageExts.contains(e); });
        QString label = type.label;
        if (label.isEmpty()) label = exts.isEmpty() ? QStringLiteral("Все файлы") : exts.join(QStringLiteral(", "));
        out << QVariantMap{{"label", label}, {"exts", exts}, {"images", images},
                           {"ext", exts.isEmpty() ? QString() : exts.first().mid(1)}};
    }
    return out;
}

QVariantList FileBrowser::places() const {
    QVariantList items;
    QStringList seen;
    auto add = [&](const QString& name, const QString& path, const char* icon) {
        const QString key = norm(path).toLower();
        if (path.isEmpty() || !QFileInfo(path).isDir() || seen.contains(key)) return;
        seen << key;
        items << QVariantMap{{"name", name}, {"path", norm(path)}, {"icon", QLatin1String(icon)}};
    };
    auto std = [](QStandardPaths::StandardLocation where) { return QStandardPaths::writableLocation(where); };
    add("Изображения", std(QStandardPaths::PicturesLocation), "image");
    add("Загрузки", std(QStandardPaths::DownloadLocation), "download");
    add("Рабочий стол", std(QStandardPaths::DesktopLocation), "folder");
    add("Документы", std(QStandardPaths::DocumentsLocation), "folder");
    add("Музыка", std(QStandardPaths::MusicLocation), "folder");
    add("Видео", std(QStandardPaths::MoviesLocation), "folder");
    add("Домашняя папка", QDir::homePath(), "folder");
#ifdef Q_OS_WIN
    for (const QFileInfo& drive : QDir::drives()) {
        const QString letter = drive.absoluteFilePath().left(1).toUpper();
        add(QStringLiteral("Диск %1:").arg(letter), letter + QStringLiteral(":/"), "drive");
    }
#else
    add("Корень", "/", "drive");
#endif
    return items;
}

QString FileBrowser::parentOf(const QString& path) const {
    if (path.isEmpty()) return {};
    QDir dir(QDir::cleanPath(path));
    if (dir.isRoot()) return {};
    const QString parent = norm(QFileInfo(dir.absolutePath()).absolutePath());
    return parent == norm(path) ? QString() : parent;
}

QString FileBrowser::startFolder(const QString& preferred) const {
    for (const QString& candidate : {preferred, QDir::homePath()})
        if (!candidate.isEmpty() && QFileInfo(candidate).isDir()) return norm(candidate);
    return norm(QDir::tempPath());
}

QVariantMap FileBrowser::listing(const QString& rawPath, const QVariantList& exts, bool dirsOnly,
                                 const QString& sort, bool descending) const {
    const QString path = norm(rawPath);
    QVariantMap result{{"path", path}, {"entries", QVariantList()}, {"error", ""}, {"truncated", false}};
    const QFileInfo folder(path);
    if (path.isEmpty() || !folder.exists()) {
        result["error"] = "Папка не найдена";
        return result;
    }
    if (!folder.isDir()) {
        result["error"] = "Не удалось прочитать папку: это не папка";
        return result;
    }
    if (!folder.isReadable()) {
        result["error"] = "Нет доступа к этой папке";
        return result;
    }
    QStringList suffixes;
    for (const QVariant& ext : exts) suffixes << ext.toString();

    struct Entry { QString name, path; bool dir; double size, mtime; };
    std::vector<Entry> folders, files;
    QDir::Filters filters = QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot;
#ifdef Q_OS_WIN
    filters |= QDir::Hidden;
#endif
    QDirIterator it(path, filters);
    while (it.hasNext()) {
        if (int(folders.size() + files.size()) >= kMaxEntries) {
            result["truncated"] = true;
            break;
        }
        it.next();
        const QFileInfo info = it.fileInfo();
        const QString name = info.fileName();
#ifndef Q_OS_WIN
        if (name.startsWith(QLatin1Char('.'))) continue;
#endif
        const bool dir = info.isDir();
        if (!dir) {
            if (dirsOnly) continue;
            if (!suffixes.isEmpty() && std::none_of(suffixes.begin(), suffixes.end(), [&](const QString& s) {
                    return name.endsWith(s, Qt::CaseInsensitive);
                }))
                continue;
        }
        if (!info.exists()) continue;                        // битая ссылка
        (dir ? folders : files).push_back({name, norm(info.absoluteFilePath()), dir,
                                           dir ? 0.0 : double(info.size()),
                                           info.lastModified().toMSecsSinceEpoch() / 1000.0});
    }
    const auto less = [&](const Entry& a, const Entry& b) {
        if (sort == QLatin1String("size") && a.size != b.size) return a.size < b.size;
        if (sort == QLatin1String("date") && a.mtime != b.mtime) return a.mtime < b.mtime;
        return a.name.toLower() < b.name.toLower();
    };
    QVariantList entries;
    for (auto* group : {&folders, &files}) {                  // папки всегда сверху
        std::stable_sort(group->begin(), group->end(),
                         [&](const Entry& a, const Entry& b) { return descending ? less(b, a) : less(a, b); });
        for (const Entry& e : *group)
            entries << QVariantMap{{"name", e.name}, {"path", e.path}, {"dir", e.dir},
                                   {"image", !e.dir && isImage(e.name)}, {"size", e.size}, {"mtime", e.mtime}};
    }
    result["entries"] = entries;
    return result;
}

QString FileBrowser::checkWritable(const QString& folder) const {
    const QString path = norm(folder);
    if (path.isEmpty() || !QFileInfo(path).isDir()) return "Папка не существует";
    QTemporaryFile probe(path + QStringLiteral("/uni-write-test-XXXXXX"));
    if (!probe.open() || probe.write("test") != 4)
        return QStringLiteral("Нельзя создать файл в этой папке: ") + probe.errorString();
    return {};
}

bool FileBrowser::exists(const QString& path) const { return !path.isEmpty() && QFileInfo::exists(norm(path)); }

QString FileBrowser::join(const QString& folder, const QString& name) const {
    QString clean;
    for (const QChar ch : name)
        clean += (QStringLiteral("<>:\"/\\|?*").contains(ch) || ch.unicode() < 32) ? QChar('_') : ch;
    while (!clean.isEmpty() && (clean.front() == ' ' || clean.front() == '.')) clean.remove(0, 1);
    while (!clean.isEmpty() && (clean.back() == ' ' || clean.back() == '.')) clean.chop(1);
    return clean.isEmpty() ? QString() : norm(norm(folder) + QLatin1Char('/') + clean);
}

QImage ThumbProvider::requestImage(const QString& id, QSize* size, const QSize& requested) {
    const QString path = QUrl::fromPercentEncoding(id.section(QLatin1Char('?'), 0, 0).toUtf8());
    const int side = std::max(requested.width(), requested.height()) > 192 ? 420 : 192;
    const QString key = QString::number(side) + QLatin1Char(':') +
                        QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch()) + QLatin1Char(':') + path;
    {
        QMutexLocker lock(&mutex_);
        if (const QImage* hit = cache_.object(key)) {
            if (size) *size = hit->size();
            return *hit;
        }
    }
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize full = reader.size();
    if (full.isValid() && std::max(full.width(), full.height()) > side)
        reader.setScaledSize(full.scaled(side, side, Qt::KeepAspectRatio));
    const QImage image = reader.read();
    if (size) *size = image.size();
    QMutexLocker lock(&mutex_);
    cache_.insert(key, new QImage(image));
    return image;
}

}  // namespace uni
