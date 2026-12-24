#include "question_model.hpp"
#include <algorithm>
#include <foluma/question.hpp>

namespace foluma::quick
{
namespace
{
std::string blockText(const State &state, const Block &block)
{
    return state.source.substr(block.begin, block.end - block.begin);
}
bool waiting(const Question &question)
{
    return !question.answered && (question.choice || !question.note.empty());
}
int index(const std::optional<std::size_t> &value)
{
    return value ? static_cast<int>(*value) : -1;
}
} // namespace
void QuestionModel::setSession(DocumentSession *session)
{
    if (session == session_) {
        return;
    }
    if (session_) {
        disconnect(session_, nullptr, this, nullptr);
    }
    session_ = session;
    if (session_) {
        connect(session_, &DocumentSession::changed, this, &QuestionModel::update);
    }
    emit sessionChanged();
    update();
}
QVariantMap QuestionModel::read(const QString &markdown) const
{
    const auto question = readQuestion(markdown.toStdString());
    if (!question) {
        return {};
    }
    QVariantList options;
    for (const auto &option : question->options) {
        options.push_back(QVariantMap{{"name", QString::fromStdString(option.name)},
                                      {"text", QString::fromStdString(option.text)},
                                      {"image", QString::fromStdString(option.image)}});
    }
    return {{"id", QString::fromStdString(question->id)},
            {"title", QString::fromStdString(question->title)},
            {"text", QString::fromStdString(question->text)},
            {"note", QString::fromStdString(question->note)},
            {"answered", question->answered},
            {"choice", index(question->choice)},
            {"suggested", index(question->suggested)},
            {"options", options}};
}
bool QuestionModel::answer(const QString &blockId, int choice, const QString &note, bool answered)
{
    if (!session_) {
        return false;
    }
    const auto &state = session_->session()->state();
    const auto block = std::ranges::find(state.blocks, blockId.toStdString(), &Block::id);
    if (block == state.blocks.end() || block->type != "question") {
        return false;
    }
    const auto before = blockText(state, *block);
    const auto question = readQuestion(before);
    if (!question || choice >= static_cast<int>(question->options.size())) {
        return false;
    }
    const auto after = writeAnswer(before, choice < 0 ? std::nullopt : std::optional(static_cast<std::size_t>(choice)),
                                   note.toStdString(), answered);
    if (after == writeAnswer(before, question->choice, question->note, question->answered)) {
        return true;
    }
    return session_->submit({{state.documentId, block->id, "block.text", after}}, session_->revision());
}
bool QuestionModel::markSent()
{
    if (!session_) {
        return false;
    }
    const auto &state = session_->session()->state();
    std::vector<Edit> edits;
    for (const auto &block : state.blocks) {
        if (block.type != "question") {
            continue;
        }
        const auto text = blockText(state, block);
        if (const auto question = readQuestion(text); question && waiting(*question)) {
            edits.push_back(
                {state.documentId, block.id, "block.text", writeAnswer(text, question->choice, question->note, true)});
        }
    }
    return !edits.empty() && session_->submit(edits, session_->revision());
}
void QuestionModel::update()
{
    QVariantList ready;
    int open = 0;
    if (session_ && session_->editable()) {
        const auto &state = session_->session()->state();
        for (const auto &block : state.blocks) {
            const auto question = block.type == "question" ? readQuestion(blockText(state, block)) : std::nullopt;
            if (!question || question->answered) {
                continue;
            }
            ++open;
            if (waiting(*question)) {
                ready.push_back(QVariantMap{
                    {"title", QString::fromStdString(question->title)},
                    {"answer",
                     question->choice ? QString::fromStdString(question->options[*question->choice].name) : QString{}},
                    {"note", QString::fromStdString(question->note)}});
            }
        }
    }
    if (ready != ready_ || open != open_) {
        ready_ = std::move(ready);
        open_ = open;
        emit questionsChanged();
    }
}
} // namespace foluma::quick
