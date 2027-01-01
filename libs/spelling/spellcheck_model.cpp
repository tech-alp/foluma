#include "spellcheck_model.hpp"

namespace foluma::spelling
{
int MarkdownSpellcheck::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(report_.issues.size());
}

QVariant MarkdownSpellcheck::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const auto &issue = report_.issues.at(index.row());
    switch (role) {
    case WordRole:
        return issue.word;
    case SuggestionsRole:
        return issue.suggestions;
    }
    return {};
}

QHash<int, QByteArray> MarkdownSpellcheck::roleNames() const
{
    return {{WordRole, "word"}, {SuggestionsRole, "suggestions"}};
}

void MarkdownSpellcheck::check(const QString &markdown, const QString &dictionary)
{
    auto next = checkMarkdown(markdown, dictionary);
    beginResetModel();
    report_ = std::move(next);
    endResetModel();
    emit resultChanged();
}
} // namespace foluma::spelling
