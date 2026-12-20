#pragma once

#include <foluma/document.hpp>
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
class Plugin
{
public:
    virtual ~Plugin() = default;
    virtual std::string type() const = 0;
    virtual unsigned apiVersion() const { return 1; }
    virtual std::vector<ViewBlockSpec> viewBlocks() const { return {}; }
    virtual bool acceptsViewSource(std::string_view, const State &, bool) const { return false; }
    virtual State decode(const Input &) const = 0;
    virtual std::string rewrite(const State &, const std::vector<Edit> &) const = 0;
};
class Registry
{
public:
    void add(std::shared_ptr<const Plugin>);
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
