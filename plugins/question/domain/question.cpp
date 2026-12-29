#include <algorithm>
#include <foluma/question.hpp>
#include <regex>

namespace foluma
{
namespace
{
const std::regex
    marker(R"(^[ \t]*<!-- foluma-question:([A-Za-z0-9_-]{1,64})(?: suggest=([1-9][0-9]?))?( answered)? -->[ \t]*$)");
const std::regex item(R"(^( {0,3})[-*+][ \t]+\[([ xX])\][ \t]+(.*)$)");

std::vector<std::string> split(const std::string &text)
{
    std::vector<std::string> lines{{}};
    for (const char c : text) {
        if (c == '\n') {
            lines.emplace_back();
        }
        else if (c != '\r') {
            lines.back() += c;
        }
    }
    return lines;
}
std::string trimmed(const std::string &text)
{
    const auto begin = text.find_first_not_of(" \t\r\n");
    return begin == std::string::npos ? std::string{}
                                      : text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}
// Where the parts of a question are in its lines.
struct Layout
{
    std::vector<std::string> lines;
    std::vector<std::size_t> items;
    // First line of the note, or the number of lines.
    std::size_t note = 0;
};
Layout layout(const std::string &markdown)
{
    Layout result{split(markdown), {}, 0};
    const auto &lines = result.lines;
    static const std::regex fence(R"(^ {0,3}(?:```|~~~).*$)"), quote(R"(^ {0,3}>.*$)");
    std::string indent;
    bool code = false;
    result.note = lines.size();
    for (std::size_t i = 2; i < lines.size(); ++i) {
        std::smatch found;
        if (std::regex_match(lines[i], fence)) {
            code = !code;
        }
        else if (code) {
            continue;
        }
        // An item with another indent belongs to the text of an option.
        else if (std::regex_match(lines[i], found, item) && (result.items.empty() || found[1] == indent)) {
            indent = found[1];
            result.items.push_back(i);
        }
        else if (!result.items.empty() && std::regex_match(lines[i], quote)) {
            result.note = i;
            break;
        }
    }
    return result;
}
QuestionOption readOption(const std::string &first, const std::vector<std::string> &lines, std::size_t from,
                          std::size_t to)
{
    static const std::regex image(R"(^[ \t]*!\[[^\]]*\]\([^()\s]+\)[ \t]*$)");
    static const std::regex imageLayout(R"(^[ \t]*<!-- foluma-image:.*-->[ \t]*$)");
    static const std::regex bold(R"(^\*\*(.+?)\*\*[ \t]*([\s\S]*)$)");
    QuestionOption option;
    auto text = first;
    for (auto i = from; i < to; ++i) {
        if (option.image.empty() && std::regex_match(lines[i], image)) {
            option.image = trimmed(lines[i]);
        }
        else if (!std::regex_match(lines[i], imageLayout)) {
            text += "\n" + trimmed(lines[i]);
        }
    }
    text = trimmed(text);
    std::smatch parts;
    if (std::regex_match(text, parts, bold)) {
        option.name = parts[1];
        option.text = parts[2];
    }
    else {
        option.name = text;
    }
    return option;
}
} // namespace
std::optional<Question> readQuestion(const std::string &markdown)
{
    const auto [lines, items, note] = layout(markdown);
    static const std::regex heading(R"(^ {0,3}#{1,6}[ \t]+(.*?)(?:[ \t]+#+)?[ \t]*$)");
    std::smatch title, mark;
    if (lines.size() < 3 || items.size() < 2 || !std::regex_match(lines[0], title, heading) ||
        !std::regex_match(lines[1], mark, marker)) {
        return {};
    }
    Question result;
    result.id = mark[1];
    result.title = title[1];
    result.answered = mark[3].matched;
    if (mark[2].matched) {
        result.suggested = std::stoul(mark[2]) - 1;
    }
    for (std::size_t i = 2; i < items.front(); ++i) {
        result.text += lines[i] + "\n";
    }
    result.text = trimmed(result.text);
    for (std::size_t i = 0; i < items.size(); ++i) {
        std::smatch parts;
        std::regex_match(lines[items[i]], parts, item);
        if (parts[2] != " ") {
            if (result.choice) {
                return {};
            }
            result.choice = i;
        }
        result.options.push_back(readOption(parts[3], lines, items[i] + 1, i + 1 < items.size() ? items[i + 1] : note));
    }
    for (auto i = note; i < lines.size(); ++i) {
        static const std::regex prefix(R"(^ {0,3}> ?)");
        result.note += std::regex_replace(lines[i], prefix, "") + "\n";
    }
    result.note = trimmed(result.note);
    if (result.title.empty() || (result.suggested && *result.suggested >= items.size()) ||
        std::ranges::any_of(result.options, [](const auto &option) { return option.name.empty(); })) {
        return {};
    }
    return result;
}
std::string writeAnswer(const std::string &markdown, std::optional<std::size_t> choice, const std::string &note,
                        bool answered)
{
    auto [lines, items, noteBegin] = layout(markdown);
    const auto before = readQuestion(markdown);
    if (!before || (choice && *choice >= items.size())) {
        throw std::runtime_error("Not an answer to this question");
    }
    lines[1] = "<!-- foluma-question:" + before->id +
               (before->suggested ? " suggest=" + std::to_string(*before->suggested + 1) : "") +
               (answered ? " answered" : "") + " -->";
    for (std::size_t i = 0; i < items.size(); ++i) {
        auto &line = lines[items[i]];
        line[line.find('[') + 1] = choice == i ? 'x' : ' ';
    }
    const auto text = trimmed(note);
    if (text != before->note) {
        lines.resize(noteBegin);
        while (trimmed(lines.back()).empty()) {
            lines.pop_back();
        }
        if (!text.empty()) {
            lines.emplace_back();
            for (const auto &line : split(text)) {
                lines.push_back(line.empty() ? ">" : "> " + line);
            }
        }
    }
    std::string result;
    for (const auto &line : lines) {
        result += (result.empty() ? "" : "\n") + line;
    }
    return result;
}
SectionBlock questionBlock()
{
    return {"question", [](const std::string &markdown) { return readQuestion(markdown).has_value(); }, 1,
            "## Which one?\n<!-- foluma-question:which suggest=1 -->\n\nWhy it matters.\n\n"
            "- [ ] **First** What it means.\n  ![](first.svg)\n- [ ] **Second** What it means.\n"};
}
} // namespace foluma
