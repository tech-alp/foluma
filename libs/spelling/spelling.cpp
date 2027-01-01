#include "spelling.hpp"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QSet>
#include <Sonnet/Speller>
#include <foluma/render.hpp>
#include <utility>

namespace foluma::spelling
{
QStringList dictionaries()
{
#ifdef FOLUMA_SONNET_PLUGIN_ROOT
    if (QCoreApplication::instance()) {
        QCoreApplication::addLibraryPath(QStringLiteral(FOLUMA_SONNET_PLUGIN_ROOT));
    }
#endif
    auto codes = Sonnet::Speller().availableDictionaries().values();
    codes.removeDuplicates();
    codes.sort();
    return codes;
}

QList<WordSpan> wordsInProse(const QString &prose)
{
    static const QRegularExpression chunks(QStringLiteral(R"(\S+)"), QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression wordPattern(QStringLiteral(R"(^\p{L}[\p{L}\p{M}]*(?:['’]\p{L}[\p{L}\p{M}]*)*$)"));
    static const QRegularExpression camelCase(QStringLiteral(R"(\p{Ll}\p{Lu})"));
    static const QString punctuation = QStringLiteral("()[]{}\"“”‘’«».,?!:;…—–");
    QList<WordSpan> spans;
    for (auto matches = chunks.globalMatch(prose); matches.hasNext();) {
        const auto match = matches.next();
        auto token = match.capturedView();
        auto offset = match.capturedStart();
        while (!token.isEmpty() && punctuation.contains(token.front())) {
            token = token.sliced(1);
            ++offset;
        }
        while (!token.isEmpty() && punctuation.contains(token.back())) {
            token.chop(1);
        }
        if (token.size() < 2 || token.size() > 64 || !wordPattern.matchView(token).hasMatch() ||
            camelCase.matchView(token).hasMatch()) {
            continue;
        }
        const auto word = token.toString();
        if (word != word.toUpper()) {
            spans.append({word, offset, token.size()});
        }
    }
    return spans;
}

Report checkMarkdown(const QString &markdown, const QString &dictionary)
{
    const auto input = markdown.size() <= maxMarkdownBytes ? markdown.toUtf8() : QByteArray{};
    if (markdown.size() > maxMarkdownBytes || input.size() > maxMarkdownBytes) {
        return {.error =
                    QCoreApplication::translate("Spelling", "The spelling check accepts up to 128 KiB of Markdown.")};
    }
    if (dictionary.isEmpty() || !dictionaries().contains(dictionary)) {
        return {.error = QCoreApplication::translate("Spelling", "The requested spelling dictionary is unavailable.")};
    }
    const Sonnet::Speller speller(dictionary);
    if (!speller.isValid()) {
        return {.error =
                    QCoreApplication::translate("Spelling", "The spelling backend could not open the dictionary.")};
    }

    constexpr qsizetype maxWords = 1000;
    constexpr qsizetype maxIssues = 60;
    constexpr qsizetype maxSuggestions = 5;
    Report result;
    QSet<QString> checked;
    const auto prose = markdownProse({input.constData(), static_cast<std::size_t>(input.size())});
    const auto text = QString::fromUtf8(prose);
    for (const auto &span : wordsInProse(text)) {
        auto word = span.word.normalized(QString::NormalizationForm_C);
        if (checked.contains(word)) {
            continue;
        }
        if (checked.size() == maxWords || result.issues.size() == maxIssues) {
            result.truncated = true;
            break;
        }
        checked.insert(word);
        if (!speller.isCorrect(word)) {
            auto suggestions = speller.suggest(word).mid(0, maxSuggestions);
            result.issues.push_back({.word = std::move(word), .suggestions = std::move(suggestions)});
        }
    }
    return result;
}
} // namespace foluma::spelling
