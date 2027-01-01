#include "document_files.hpp"
#include "commands.hpp"
#include "document_export.hpp"

#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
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

namespace
{
int exportInput(const QString &id, const QString &inputPath, const QString &destination,
                const files::ExportOptions &options, bool compatibility)
{
    const auto format = files::exportFormat(id);
    if (!format) {
        std::fputs("Unknown or unavailable export format. See 'export formats'.\n", stderr);
        return 2;
    }
    QFile input(inputPath);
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
    const auto result = files::exportDocument(text, *format, destination, options);
    if (!result) {
        std::fputs(qUtf8Printable(result.error + '\n'), stderr);
        return 1;
    }
    const auto path = QFileInfo(destination).absoluteFilePath();
    if (compatibility) {
        return writeJson({{"pdf", path}});
    }
    return writeJson({{"format", id}, {"file", path}, {"bytes", result.bytes}});
}
void offscreen()
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
}
} // namespace

int pdf(int argc, char **argv)
{
    offscreen();
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 4) {
        std::fputs("Expected 'pdf INPUT.md OUTPUT.pdf'.\n", stderr);
        return 2;
    }
    return exportInput("pdf", args.at(2), args.at(3), {}, true);
}
int exportFile(int argc, char **argv)
{
    offscreen();
    QGuiApplication app(argc, argv);
    const auto args = app.arguments();
    if (args == QStringList{args.first(), "export", "formats"}) {
        QJsonArray formats;
        for (const auto &descriptor : files::exportFormats()) {
            formats.append(QJsonObject{{"id", descriptor.id},
                                       {"title", descriptor.title},
                                       {"suffix", descriptor.suffix},
                                       {"description", descriptor.description},
                                       {"pageOptions", descriptor.pageOptions}});
        }
        return writeJson({{"formats", formats}});
    }
    if (args.size() != 5 && args.size() != 9) {
        std::fputs("Expected 'export FORMAT INPUT.md OUTPUT [--paper a4|letter --margins 8|16|24]'.\n", stderr);
        return 2;
    }
    files::ExportOptions options;
    if (args.size() == 9) {
        const auto paper = args.at(6);
        bool validMargin = false;
        const int margin = args.at(8).toInt(&validMargin);
        if (args.at(5) != "--paper" || args.at(7) != "--margins" || (paper != "a4" && paper != "letter") ||
            !validMargin) {
            std::fputs("Use --paper a4|letter --margins 8|16|24.\n", stderr);
            return 2;
        }
        options = {paper == "letter" ? files::ExportPageSize::Letter : files::ExportPageSize::A4, margin};
    }
    return exportInput(args.at(2), args.at(3), args.at(4), options, false);
}
} // namespace foluma::cli
