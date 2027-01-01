#pragma once

#include <foluma/document.hpp>
#include <foluma/render.hpp>
#include <functional>
#include <map>
#include <optional>
#include <string_view>

namespace foluma
{
struct SectionPosition
{
    int x = 0, y = 0;
};
struct Section
{
    std::string id, title, description;
    std::size_t begin, end, headingBegin;
    std::optional<SectionPosition> position;
};
// The comment below a heading that gives the section to a plugin: <!-- foluma-NAME:ID -->.
struct SectionMarker
{
    std::string name = "task";
    // Also allows <!-- foluma-NAME:ID x=1 y=2 -->.
    bool position = false;
};
struct Input
{
    std::string source, metadata;
    std::size_t bodyBegin = 0, bodyEnd = 0;
    std::vector<Section> sections;
};
struct ViewBlockSpec
{
    std::string type;
    unsigned version;
    std::string example;
};
// The new source of a command, and what must hold once the codec has parsed it.
struct Rewrite
{
    std::string source;
    // Throws when the parsed result is not what the command meant; may refer to the state it came from.
    std::function<void(const State &after)> check = {};
};
// What a plugin changes in its own data when blocks that it owns are removed.
struct Removal
{
    std::size_t begin, end;
    std::string text;
    std::function<void(const State &after)> check = {};
};
class Plugin
{
public:
    virtual ~Plugin() = default;
    virtual std::string type() const = 0;
    virtual unsigned apiVersion() const { return 1; }
    virtual SectionMarker sectionMarker() const { return {}; }
    virtual std::vector<ViewBlockSpec> viewBlocks() const { return {}; }
    virtual bool acceptsViewSource(std::string_view, const State &, bool) const { return false; }
    virtual State decode(const Input &) const = 0;
    virtual Rewrite rewrite(const State &, const std::vector<Edit> &) const = 0;
    // `ids` are the task ids of the removed headings; the text below a heading stays in the document.
    virtual Removal removeHeadings(const State &, const std::vector<std::string> &ids) const;
};
// Part of any document that a view shows as one block of type `name`: a heading with the comment
// <!-- foluma-NAME:ID --> below it, the text up to its checklist, and a quote right after that.
struct SectionBlock
{
    std::string name;
    // A text that it refuses stays ordinary Markdown.
    std::function<bool(const std::string &markdown)> accepts;
    unsigned version = 1;
    std::string example = {};
};
// A custom, top-level fenced Markdown block. Return false for malformed or unsupported payloads.
struct FencedBlockSpec
{
    std::string type; // A namespaced fence info string, e.g. "foluma-milestone".
    std::function<bool(std::string_view)> accepts;
};
class Registry
{
public:
    void add(std::shared_ptr<const Plugin>);
    void add(SectionBlock block) { sectionBlocks_.push_back(std::move(block)); }
    const std::vector<SectionBlock> &sectionBlocks() const { return sectionBlocks_; }
    void add(FencedBlockSpec block);
    bool acceptsFencedBlock(const BlockExtension &block, std::string_view source) const;
    // Null for a type that no plugin owns; get() throws instead.
    std::shared_ptr<const Plugin> find(const std::string &) const;
    std::shared_ptr<const Plugin> get(const std::string &) const;
    std::vector<std::shared_ptr<const Plugin>> plugins() const;

private:
    std::map<std::string, std::shared_ptr<const Plugin>> plugins_;
    std::vector<SectionBlock> sectionBlocks_;
    std::map<std::string, std::function<bool(std::string_view)>, std::less<>> fencedBlocks_;
};
class MarkdownCodec final : public Codec
{
public:
    explicit MarkdownCodec(Registry registry) : registry_(std::move(registry)) {}
    State parse(std::string) const override;
    State apply(const State &, const std::vector<Edit> &) const override;

private:
    Registry registry_;
};
bool validUtf8(const std::string &);
// A top-level fenced code block at [begin, end) of its text; `code.language` is the whole info string.
struct CodeFence
{
    MarkdownCode code;
    std::size_t begin = 0, end = 0;
};
std::vector<CodeFence> fencedCode(const std::string &);
} // namespace foluma
