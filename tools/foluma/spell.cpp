#include "commands.hpp"
#include "spelling.hpp"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QStringDecoder>
#include <cstdio>

namespace foluma::cli
{
int spell(const QStringList &args)
{
    if (args == QStringList{QStringLiteral("languages")}) {
        return writeJson({{"dictionaries", QJsonArray::fromStringList(spelling::dictionaries())}});
    }
    if (args.size() != 2) {
        std::fputs("Expected 'spell languages' or 'spell DICTIONARY FILE'. See --help.\n", stderr);
        return 2;
    }
    if (!QFileInfo(args[1]).isFile()) {
        std::fputs("Choose a regular Markdown file.\n", stderr);
        return 1;
    }
    QFile file(args[1]);
    if (!file.open(QIODevice::ReadOnly)) {
        std::fputs(qUtf8Printable(file.errorString() + '\n'), stderr);
        return 1;
    }
    const auto bytes = file.read(spelling::maxMarkdownBytes + 1);
    if (file.error() != QFileDevice::NoError || bytes.size() > spelling::maxMarkdownBytes) {
        std::fputs("Cannot read Markdown or it exceeds 128 KiB.\n", stderr);
        return 1;
    }
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    const QString markdown = decoder(bytes);
    if (decoder.hasError()) {
        std::fputs("The document is not valid UTF-8.\n", stderr);
        return 1;
    }
    const auto result = spelling::checkMarkdown(markdown, args[0]);
    if (!result.error.isEmpty()) {
        std::fputs(qUtf8Printable(result.error + '\n'), stderr);
        return 1;
    }
    QJsonArray issues;
    for (const auto &issue : result.issues) {
        issues.append(
            QJsonObject{{"word", issue.word}, {"suggestions", QJsonArray::fromStringList(issue.suggestions)}});
    }
    return writeJson({{"dictionary", args[0]}, {"issues", issues}, {"truncated", result.truncated}});
}
} // namespace foluma::cli
