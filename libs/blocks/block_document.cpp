#include <foluma/block_document.hpp>

#include <algorithm>
#include <cmath>
#include <regex>
#include <set>
#include <stdexcept>
#include <utility>

namespace foluma
{
namespace
{
using Json = nlohmann::json;
constexpr std::size_t maxBytes = JsonBlockCodec::MaxSourceBytes;
constexpr std::size_t maxBlocks = 4096;
// Reject magnitudes where an overflowing signed/unsigned 64-bit integer may have fallen back to double.
constexpr double maxFloatMagnitude = 9223372036854775808.0;
[[noreturn]] void fail(const std::string &message)
{
    throw std::runtime_error(message);
}
Json parseJson(std::string_view source)
{
    if (source.size() > maxBytes) {
        fail("Block document exceeds 2 MiB");
    }
    std::vector<std::set<std::string>> keys;
    const auto check = [&](int depth, Json::parse_event_t event, Json &value) {
        if (depth > 64) {
            fail("Block JSON nesting exceeds 64 levels");
        }
        if (event == Json::parse_event_t::object_start) {
            keys.emplace_back();
        }
        else if (event == Json::parse_event_t::key && !keys.back().insert(value.get<std::string>()).second) {
            fail("Duplicate block JSON key");
        }
        else if (event == Json::parse_event_t::object_end) {
            keys.pop_back();
        }
        else if (event == Json::parse_event_t::value && value.is_number_float() &&
                 std::abs(value.get<double>()) >= maxFloatMagnitude) {
            fail("Block number outside supported range; use a string for arbitrary precision");
        }
        return true;
    };
    return Json::parse(source, check);
}
bool validId(std::string_view id)
{
    return !id.empty() && id.size() <= 64 && std::ranges::all_of(id, [](char ch) {
        return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' ||
               ch == '-';
    });
}
bool validType(const std::string &type)
{
    // Namespace-qualified types avoid clashes with built-in views and JS object prototypes.
    static const std::regex name(R"(^[a-z][a-z0-9]*[-.:][A-Za-z0-9][-A-Za-z0-9_.:]*$)");
    return type.size() <= 96 && std::regex_match(type, name);
}
bool hasExactly(const Json &object, std::initializer_list<std::string_view> fields)
{
    return object.is_object() && object.size() == fields.size() &&
           std::ranges::all_of(fields, [&](std::string_view key) { return object.contains(key); });
}
std::string requiredString(const Json &object, const char *field)
{
    const auto &value = object.at(field);
    if (!value.is_string()) {
        fail(std::string(field) + " must be a string");
    }
    return value.get<std::string>();
}
BlockDocument decodeDocument(const Json &json)
{
    if (!hasExactly(json, {"format", "version", "id", "blocks"}) || json.at("format") != "foluma.blocks" ||
        !json.at("version").is_number_integer() || json.at("version") != 1) {
        fail("Unsupported block document format or version");
    }
    BlockDocument document;
    document.id = requiredString(json, "id");
    const auto &nodes = json.at("blocks");
    if (!validId(document.id) || !nodes.is_array() || nodes.size() > maxBlocks) {
        fail("Invalid block document id or block list");
    }
    std::set<std::string> ids;
    for (const auto &node : nodes) {
        if (!hasExactly(node, {"id", "type", "properties"})) {
            fail("Block v1 requires id, type and properties; children are not supported");
        }
        auto id = requiredString(node, "id");
        auto type = requiredString(node, "type");
        if (!validId(id) || !ids.insert(id).second || !validType(type) || !node.at("properties").is_object()) {
            fail("Invalid or duplicate block id, type or properties");
        }
        document.blocks.push_back({.id = std::move(id), .type = std::move(type), .properties = node.at("properties")});
    }
    return document;
}
std::string encodeDocument(const BlockDocument &document)
{
    Json blocks = Json::array();
    for (const auto &node : document.blocks) {
        blocks.push_back({{"id", node.id}, {"type", node.type}, {"properties", node.properties}});
    }
    const Json json = {{"format", "foluma.blocks"}, {"version", 1}, {"id", document.id}, {"blocks", std::move(blocks)}};
    auto source = json.dump(2) + '\n';
    if (source.size() > maxBytes) {
        fail("Block document exceeds 2 MiB");
    }
    return source;
}
State stateFor(std::shared_ptr<const BlockDocument> document, std::string source)
{
    State state;
    state.documentId = document->id;
    state.type = "foluma.blocks";
    state.model = std::move(document);
    // Native ids belong to BlockDocument; no fabricated Markdown ranges in state.blocks.
    // The immutable model is authoritative. Session snapshots carry its serialized bytes.
    state.source = std::move(source);
    return state;
}
void applyProperty(BlockDocument &document, const Edit &edit)
{
    if (edit.documentId != document.id || edit.operation != "block.property") {
        fail("Native blocks accept scoped block.property edits");
    }
    const auto node = std::ranges::find(document.blocks, edit.targetId, &BlockNode::id);
    if (node == document.blocks.end() || edit.argument.empty() || edit.argument.size() > 128) {
        fail("Unknown block or invalid property name");
    }
    const auto *value = std::get_if<std::string>(&edit.value);
    if (!value) {
        fail("Block property requires a JSON value");
    }
    node->properties[edit.argument] = parseJson(*value);
}
} // namespace

JsonBlockCodec::JsonBlockCodec(BlockValidators validators) : validators_(std::move(validators)) {}
void JsonBlockCodec::validate(const BlockDocument &document) const
{
    for (const auto &block : document.blocks) {
        if (const auto it = validators_.find(block.type); it != validators_.end() && !it->second(block.properties)) {
            fail("Invalid properties for block " + block.id + " of type " + block.type);
        }
    }
}
State JsonBlockCodec::parse(std::string source) const
{
    auto document = std::make_shared<BlockDocument>(decodeDocument(parseJson(source)));
    validate(*document);
    return stateFor(std::move(document), std::move(source));
}
State JsonBlockCodec::apply(const State &before, const std::vector<Edit> &edits) const
{
    const auto original = std::dynamic_pointer_cast<const BlockDocument>(before.model);
    if (!original) {
        fail("Missing native block document");
    }
    auto document = std::make_shared<BlockDocument>(*original);
    for (const auto &edit : edits) {
        applyProperty(*document, edit);
    }
    validate(*document);
    if (std::ranges::equal(document->blocks, original->blocks, [](const BlockNode &a, const BlockNode &b) {
            return a.id == b.id && a.type == b.type && a.properties.dump() == b.properties.dump();
        })) {
        return before;
    }
    auto source = encodeDocument(*document);
    // Verify the persisted result's aggregate size, nesting and valid UTF-8.
    (void) parseJson(source);
    return stateFor(std::move(document), std::move(source));
}
} // namespace foluma
