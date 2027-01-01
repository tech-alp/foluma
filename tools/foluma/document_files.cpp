#include "document_files.hpp"
#include "commands.hpp"

#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonObject>
#include <cstdio>

namespace foluma::cli
{
int attachment(const QStringList &args)
{
    if (args.size() != 2) {
        std::fputs("Expected 'attachment DOCUMENT.md FILE'.\n", stderr);
        return 2;
    }
    const auto markdown =
        files::attachmentMarkdown(args.at(0), QUrl::fromLocalFile(QFileInfo(args.at(1)).absoluteFilePath()));
    if (markdown.isEmpty()) {
        std::fputs("Choose an existing project-relative regular file (up to 64 MiB).\n", stderr);
        return 1;
    }
    const auto info = files::inspectAttachment(args.at(0), markdown);
    return writeJson(
        {{"markdown", markdown}, {"path", info.relativePath}, {"mimeType", info.mimeType}, {"bytes", info.bytes}});
}

int pdf(int argc, char **argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 4) {
        std::fputs("Expected 'pdf INPUT.md OUTPUT.pdf'.\n", stderr);
        return 2;
    }
    QFile input(args.at(2));
    if (!input.open(QIODevice::ReadOnly)) {
        std::fputs(qUtf8Printable(input.errorString() + '\n'), stderr);
        return 1;
    }
    constexpr qint64 maxMarkdownBytes = 2 * 1024 * 1024;
    const auto bytes = input.read(maxMarkdownBytes + 1);
    const auto text = QString::fromUtf8(bytes);
    if (input.error() != QFileDevice::NoError || bytes.size() > maxMarkdownBytes || text.toUtf8() != bytes) {
        std::fputs("Choose valid UTF-8 Markdown up to 2 MiB.\n", stderr);
        return 1;
    }
    const auto error = files::exportPdf(text, args.at(3));
    if (!error.isEmpty()) {
        std::fputs(qUtf8Printable(error + '\n'), stderr);
        return 1;
    }
    return writeJson({{"pdf", QFileInfo(args.at(3)).absoluteFilePath()}});
}
} // namespace foluma::cli
