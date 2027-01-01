#pragma once

#include <QString>
#include <QUrl>

namespace foluma::files
{
struct Attachment
{
    QString relativePath, absolutePath, name, mimeType;
    qint64 bytes = 0;
    explicit operator bool() const { return !absolutePath.isEmpty(); }
};

// Resolve only a standalone marked link, relative to the saved Markdown document.
// No content is opened and no files are copied.
Attachment inspectAttachment(const QString &documentPath, const QString &markdown);
// An explicitly selected, existing project file becomes a standard Markdown link.
QString attachmentMarkdown(const QString &documentPath, const QUrl &selected);

// Static Markdown export; images are represented by their alt text, interactive views by source.
// Requires QGuiApplication. Returns an error on failure and never replaces a destination.
QString exportPdf(const QString &markdown, const QString &destination);
} // namespace foluma::files
