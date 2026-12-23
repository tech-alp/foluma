#pragma once

#include <foluma/document.hpp>
#include <functional>
#include <map>
#include <string_view>

namespace foluma
{
struct Section
{
    std::string id, title, description;
    std::size_t begin, end, headingBegin;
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
    virtual std::vector<ViewBlockSpec> viewBlocks() const { return {}; }
    virtual bool acceptsViewSource(std::string_view, const State &, bool) const { return false; }
    virtual State decode(const Input &) const = 0;
    virtual Rewrite rewrite(const State &, const std::vector<Edit> &) const = 0;
    // `ids` are the task ids of the removed headings; the text below a heading stays in the document.
    virtual Removal removeHeadings(const State &, const std::vector<std::string> &ids) const;
};
class Registry
{
public:
    void add(std::shared_ptr<const Plugin>);
    // Null for a type that no plugin owns; get() throws instead.
    std::shared_ptr<const Plugin> find(const std::string &) const;
    std::shared_ptr<const Plugin> get(const std::string &) const;
    std::vector<std::shared_ptr<const Plugin>> plugins() const;

private:
    std::map<std::string, std::shared_ptr<const Plugin>> plugins_;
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
} // namespace foluma
