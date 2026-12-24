#pragma once

#include <foluma/markdown.hpp>

namespace foluma
{
struct QuestionOption
{
    // `image` is the Markdown line of its picture.
    std::string name, text, image;
};
// A question to the reader. It is ordinary Markdown: a heading, the comment <!-- foluma-question:ID -->,
// an explanation, a checklist with one item per option, and the reader's note as a quote.
struct Question
{
    std::string id, title, text, note;
    std::vector<QuestionOption> options;
    // Indexes of options: what the reader picked and what the author suggests.
    std::optional<std::size_t> choice, suggested;
    // The reader sent the answer.
    bool answered = false;
};
// Nothing when the text is not a question with two or more options and at most one of them checked.
std::optional<Question> readQuestion(const std::string &markdown);
// The same Markdown with another answer; the rest of the text stays as it is.
std::string writeAnswer(const std::string &markdown, std::optional<std::size_t> choice, const std::string &note,
                        bool answered);
SectionBlock questionBlock();
} // namespace foluma
