#include "project_paths.hpp"
#include "viewer_controller.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>
#include <exception>

#ifdef FOLUMA_WITH_SPELLING
#include <foluma/render.hpp>
#include <spelling.hpp>
#endif
#ifdef FOLUMA_WITH_PROJECT_ARCHIVE
#include <project_archive.hpp>
#endif

namespace foluma::desktop
{
namespace
{
#ifdef FOLUMA_WITH_SPELLING
const QRegularExpression suggestionWord(QStringLiteral(R"(\p{L}[\p{L}\p{M}]*(?:['’]\p{L}[\p{L}\p{M}]*)*)"));
QString proseFor(const QString &markdown)
{
    return QString::fromUtf8(markdownProse(markdown.toUtf8().toStdString()));
}

// Only a proven plain source span can be modified automatically. Other prose is still reported.
int plainContentOffset(const QVariantMap &block, const QString &prose)
{
    const auto type = block.value("blockType").toString();
    if (!block.value("extensionType").toString().isEmpty() ||
        (type != "paragraph" && type != "heading" && type != "task" && type != "check")) {
        return -1;
    }
    const auto markdown = block.value("markdown").toString();
    const auto content = block.value("content").toString();
    if (content.isEmpty() || content.trimmed() != prose.trimmed()) {
        return -1;
    }
    const auto offset = markdown.indexOf(content);
    return offset >= 0 && markdown.indexOf(content, offset + content.size()) < 0 ? int(offset) : -1;
}
QString contextFor(const QString &text, qsizetype offset, qsizetype length)
{
    const auto start = (std::max) (qsizetype{0}, offset - 38);
    const auto size = (std::min) (text.size() - start, offset - start + length + 38);
    return (start > 0 ? QStringLiteral("…") : QString{}) + text.mid(start, size).simplified() +
           (start + size < text.size() ? QStringLiteral("…") : QString{});
}
#endif
#ifdef FOLUMA_WITH_PROJECT_ARCHIVE
bool localUrl(const QUrl &url)
{
    return url.isLocalFile() && url.authority().isEmpty() && !url.hasQuery() && !url.hasFragment() &&
           QFileInfo(url.toLocalFile()).isAbsolute();
}
QString archiveRoot(const QString &document)
{
    const QFileInfo file(document);
    if (!file.isFile() || project::isLink(file) || file.suffix().compare("md", Qt::CaseInsensitive) != 0 ||
        file.size() > 64LL * 1024 * 1024 || project::isLink(QFileInfo(file.absolutePath()))) {
        return {};
    }
    return file.absoluteDir().canonicalPath();
}
#endif
} // namespace
bool ViewerController::spellingAvailable() const
{
#ifdef FOLUMA_WITH_SPELLING
    return true;
#else
    return false;
#endif
}
bool ViewerController::archiveAvailable() const
{
#ifdef FOLUMA_WITH_PROJECT_ARCHIVE
    return true;
#else
    return false;
#endif
}
QStringList ViewerController::spellingDictionaries() const
{
#ifdef FOLUMA_WITH_SPELLING
    return spelling::dictionaries();
#else
    return {};
#endif
}
QVariantMap ViewerController::checkSpelling(const QString &dictionary) const
{
#ifdef FOLUMA_WITH_SPELLING
    if (model()->document()->blockNative()) {
        return {{"error", tr("This action is only available for Markdown documents.")}};
    }
    if (!model()->session()->editable() || model()->hasDrafts()) {
        return {{"error", tr("Commit the active document edit before checking spelling.")}};
    }
    const auto report = spelling::checkMarkdown(model()->source(), dictionary);
    QVariantList items;
    QHash<QString, int> issueIndex;
    for (const auto &issue : report.issues) {
        issueIndex.insert(issue.word, int(items.size()));
        items.append(QVariantMap{{"word", issue.word},
                                 {"suggestions", issue.suggestions},
                                 {"blockId", QString{}},
                                 {"context", QString{}},
                                 {"rawOffset", -1}});
    }
    // Locate a representative occurrence without changing the spelling SDK's bounded, deduplicated report.
    auto *blocks = model()->blocks();
    for (int row = 0; row < blocks->rowCount() && !items.isEmpty(); ++row) {
        const auto block = blocks->blockAt(row);
        const auto prose = proseFor(block.value("markdown").toString());
        const auto offset = plainContentOffset(block, prose);
        const auto text = offset >= 0 ? block.value("content").toString() : prose;
        for (const auto &span : spelling::wordsInProse(text)) {
            const auto found = issueIndex.constFind(span.word.normalized(QString::NormalizationForm_C));
            if (found == issueIndex.constEnd()) {
                continue;
            }
            auto issue = items.at(found.value()).toMap();
            if (issue.value("rawOffset").toInt() >= 0) {
                continue;
            }
            const auto safe = offset >= 0 && span.word == issue.value("word").toString();
            if (!safe && !issue.value("blockId").toString().isEmpty()) {
                continue;
            }
            issue.insert("blockId", block.value("blockId"));
            issue.insert("context", contextFor(text, span.offset, span.length));
            issue.insert("rawOffset", safe ? offset + int(span.offset) : -1);
            items[found.value()] = issue;
        }
    }
    return {{"items", items}, {"truncated", report.truncated}, {"error", report.error}};
#else
    Q_UNUSED(dictionary);
    return {{"error", tr("Spelling support is not installed.")}};
#endif
}
bool ViewerController::applySpellingSuggestion(quick::DocumentSession *document, qulonglong revision,
                                               const QString &dictionary, const QString &blockId, int rawOffset,
                                               const QString &word, const QString &suggestion)
{
#ifdef FOLUMA_WITH_SPELLING
    if (model()->document()->blockNative()) {
        report(tr("This action is only available for Markdown documents."));
        return false;
    }
    if (document != model()->document() || revision != model()->revision() || model()->hasDrafts() ||
        !model()->session()->editable()) {
        report(tr("The document changed. Check spelling again."));
        return false;
    }
    const auto replacement = suggestionWord.match(suggestion);
    if (suggestion.isEmpty() || replacement.capturedLength() != suggestion.size() || replacement.capturedStart() != 0) {
        report(tr("Choose a single-word suggestion or edit this block yourself."));
        return false;
    }
    const auto block = model()->blocks()->block(blockId);
    auto raw = block.value("markdown").toString();
    const auto start = plainContentOffset(block, proseFor(raw));
    const auto content = block.value("content").toString();
    bool proven = false;
    if (start >= 0 && rawOffset >= start && !word.isEmpty()) {
        for (const auto &span : spelling::wordsInProse(content)) {
            if (start + span.offset == rawOffset && span.word == word) {
                proven = true;
                break;
            }
        }
    }
    // Revalidate the actual Sonnet suggestion and the exact source range at the user's click.
    const auto checked = spelling::checkMarkdown(word, dictionary);
    if (!proven || !checked.error.isEmpty() || checked.issues.size() != 1 || checked.issues.first().word != word ||
        !checked.issues.first().suggestions.contains(suggestion)) {
        report(tr("The spelling suggestion is no longer safe to apply. Check again."));
        return false;
    }
    raw.replace(rawOffset, word.size(), suggestion);
    if (!model()->blocks()->replaceRange(blockId, raw, {}, revision)) {
        report(tr("The spelling correction could not be applied."));
        return false;
    }
    clearError();
    return true;
#else
    Q_UNUSED(document);
    Q_UNUSED(revision);
    Q_UNUSED(dictionary);
    Q_UNUSED(blockId);
    Q_UNUSED(rawOffset);
    Q_UNUSED(word);
    Q_UNUSED(suggestion);
    report(tr("Spelling support is not installed."));
    return false;
#endif
}
QString ViewerController::archiveDocumentPath() const
{
#ifdef FOLUMA_WITH_PROJECT_ARCHIVE
    if (!model()->document()->blockNative() && !archiveRoot(path()).isEmpty()) {
        return QFileInfo(path()).canonicalFilePath();
    }
#endif
    return {};
}
QString ViewerController::archiveAssetPath(const QUrl &file) const
{
#ifdef FOLUMA_WITH_PROJECT_ARCHIVE
    if (model()->document()->blockNative()) {
        return {};
    }
    const auto root = archiveRoot(path());
    if (root.isEmpty() || !localUrl(file)) {
        return {};
    }
    const auto lexicalRoot = QFileInfo(path()).absolutePath();
    const auto absolute = file.toLocalFile();
    const auto prefix = absolute.startsWith(root + '/') ? root : lexicalRoot;
    if (!absolute.startsWith(prefix + '/')) {
        return {};
    }
    const auto relative = absolute.mid(prefix.size() + 1);
    QHash<QString, project::Path> seen;
    if (!project::reservePath(relative, seen) || relative.endsWith(".md", Qt::CaseInsensitive) ||
        project::ordinaryFile(root, relative).isEmpty() || QFileInfo(absolute).size() > 64LL * 1024 * 1024) {
        return {};
    }
    return relative;
#else
    Q_UNUSED(file);
    return {};
#endif
}
bool ViewerController::packProject(quick::DocumentSession *document, qulonglong revision, const QString &expectedPath,
                                   const QStringList &assets, const QUrl &destination)
{
#ifdef FOLUMA_WITH_PROJECT_ARCHIVE
    if (model()->document()->blockNative()) {
        report(tr("This action is only available for Markdown documents."));
        return false;
    }
    const auto root = archiveRoot(path());
    if (document != model()->document() || revision != model()->revision() || model()->dirty() ||
        model()->hasDrafts() || root.isEmpty() || expectedPath.isEmpty() || expectedPath != archiveDocumentPath() ||
        !model()->session()->editable()) {
        report(tr("Save the current Markdown document before packaging it."));
        return false;
    }
    if (!localUrl(destination) ||
        QFileInfo(destination.toLocalFile()).suffix().compare("zip", Qt::CaseInsensitive) != 0) {
        report(tr("Choose a new local ZIP filename."));
        return false;
    }
    try {
        const auto disk = LocalStore::load(path());
        if (disk.token != current().token || disk.source != model()->source().toUtf8()) {
            report(tr("The Markdown file changed on disk. Reload or save it before packaging."));
            return false;
        }
    }
    catch (const std::exception &error) {
        report(QString::fromUtf8(error.what()));
        return false;
    }
    const auto result = archive::pack(root, QFileInfo(path()).fileName(), assets, destination.toLocalFile());
    if (!result) {
        report(result.error);
        return false;
    }
    clearError();
    return true;
#else
    Q_UNUSED(document);
    Q_UNUSED(revision);
    Q_UNUSED(expectedPath);
    Q_UNUSED(assets);
    Q_UNUSED(destination);
    report(tr("ZIP support is not installed."));
    return false;
#endif
}
QString ViewerController::unpackProject(const QUrl &archiveFile, const QUrl &parent, const QString &newName)
{
#ifdef FOLUMA_WITH_PROJECT_ARCHIVE
    QHash<QString, project::Path> seen;
    if (!localUrl(archiveFile) ||
        QFileInfo(archiveFile.toLocalFile()).suffix().compare("zip", Qt::CaseInsensitive) != 0 || !localUrl(parent) ||
        !QFileInfo(parent.toLocalFile()).isDir() || newName.contains('/') || !project::reservePath(newName, seen)) {
        report(tr("Choose a ZIP, an existing parent folder and a safe new folder name."));
        return {};
    }
    const auto destination = QDir(parent.toLocalFile()).filePath(newName);
    const auto result = archive::unpack(archiveFile.toLocalFile(), destination);
    if (!result) {
        report(result.error);
        return {};
    }
    clearError();
    return QDir(destination).filePath(result.document);
#else
    Q_UNUSED(archiveFile);
    Q_UNUSED(parent);
    Q_UNUSED(newName);
    report(tr("ZIP support is not installed."));
    return {};
#endif
}
} // namespace foluma::desktop
