#pragma once

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>

namespace foluma::project
{
struct Path
{
    QString spelling;
    bool file;
};

inline bool reservePath(const QString &path, QHash<QString, Path> &seen)
{
    static const QRegularExpression forbidden(QStringLiteral(R"([\\:\x00-\x1f\x7f<>"|?*\x{fffd}])"));
    static const QRegularExpression devices(
        QStringLiteral(R"(^(?:con|prn|aux|nul|conin\$|conout\$|(?:com|lpt)[1-9¹²³])$)"));
    if (path.isEmpty() || path.toUtf8().size() > 512 || forbidden.match(path).hasMatch()) {
        return false;
    }
    const auto parts = QStringView(path).split(u'/');
    if (parts.size() > 16) {
        return false;
    }
    QString prefix;
    for (qsizetype i = 0; i < parts.size(); ++i) {
        const auto part = parts.at(i);
        const auto dot = part.indexOf(u'.');
        if (part.isEmpty() || part.size() > 120 || part == u"." || part == u".." || part.back() == u'.' ||
            part.trimmed() != part ||
            devices.match(part.left(dot < 0 ? part.size() : dot).trimmed().toString().toCaseFolded()).hasMatch()) {
            return false;
        }
        if (i != 0) {
            prefix += u'/';
        }
        prefix += part;
        const auto key = prefix.normalized(QString::NormalizationForm_C).toCaseFolded();
        const bool file = i + 1 == parts.size();
        const auto known = seen.constFind(key);
        if (known == seen.constEnd()) {
            seen.insert(key, {.spelling = prefix, .file = file});
        }
        else if (file || known->file || known->spelling != prefix) {
            return false;
        }
    }
    return true;
}

inline bool isLink(const QFileInfo &file)
{
    return file.isSymLink() || file.isJunction();
}

// The caller selects a local root and filenames. Do not follow links in any selected path component.
inline QString ordinaryFile(const QString &root, const QString &relative)
{
    const auto parts = QStringView(relative).split(u'/');
    QString current = root;
    for (qsizetype i = 0; i < parts.size(); ++i) {
        current = QDir(current).filePath(parts.at(i).toString());
        const QFileInfo info(current);
        if (isLink(info) || (i + 1 == parts.size() ? !info.isFile() : !info.isDir())) {
            return {};
        }
    }
    return current;
}

// Canonicalize only the explicitly chosen destination's parent; never resolve a destination link.
inline QString newDestination(const QString &requested)
{
    const QFileInfo info(requested);
    const auto name = info.fileName();
    if (name.isEmpty() || name == u"." || name == u".." || info.exists() || isLink(info)) {
        return {};
    }
    const auto parent = info.absoluteDir().canonicalPath();
    if (parent.isEmpty()) {
        return {};
    }
    return QDir(parent).filePath(name);
}

} // namespace foluma::project
