#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace foluma
{
struct Model
{
    virtual ~Model() = default;
};
// An opted-in fenced block. The byte range includes the line break before the closing fence.
struct BlockExtension
{
    std::string type;
    std::size_t begin = 0, end = 0;
    std::string_view text(std::string_view source) const
    {
        auto body = source.substr(begin, end - begin);
        if (body.ends_with("\r\n")) {
            body.remove_suffix(2);
        }
        else if (body.ends_with('\n')) {
            body.remove_suffix(1);
        }
        return body;
    }
};
// One top-level Markdown block. Its id lives only for the session; the file never stores it.
struct Block
{
    std::string id, type, taskId;
    int level = 0;
    // [begin, end) is the editable text; [end, tail) holds hidden lines that belong to it (task marker).
    std::size_t begin = 0, end = 0, tail = 0;
    std::optional<BlockExtension> extension;
};
struct State
{
    // Without a model the document is plain Markdown; type then names the unknown Foluma block, if any.
    std::string source, documentId, blockId, type;
    std::shared_ptr<const Model> model;
    std::vector<Block> blocks;
    std::uint64_t nextBlockId = 1;
};
// Gives blocks in `after` the ids of matching blocks in `before`; unmatched blocks get new ids
// starting at `next`. Returns the next unused id number.
std::uint64_t carryBlockIds(const State &before, State &after, std::uint64_t next);
struct Edit
{
    // targetId is a block id for "block." operations and a task id for plan operations.
    std::string documentId, targetId, operation;
    std::variant<std::string, bool> value;
    // Second operand, for the few operations that need one (for example a subtask id).
    std::string argument = {};
};
class Codec
{
public:
    virtual ~Codec() = default;
    virtual State parse(std::string source) const = 0;
    virtual State apply(const State &, const std::vector<Edit> &) const = 0;
};
// All replacements address one published block snapshot. Subsequent operations
// address domain IDs in order; those IDs are independent of block positions.
struct ChangeSet
{
    std::vector<Edit> replacements, operations;
};
struct Result
{
    bool changed = false;
    std::string error;
    explicit operator bool() const { return error.empty(); }
};
} // namespace foluma
