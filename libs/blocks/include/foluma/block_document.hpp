#pragma once

#include <foluma/document.hpp>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>

namespace foluma
{
// Canonical native data. Ids persist independently of the positions of blocks.
struct BlockNode
{
    std::string id, type;
    nlohmann::json properties;
};
struct BlockDocument final : Model
{
    std::string id;
    std::vector<BlockNode> blocks;
};
using BlockValidators = std::map<std::string, std::function<bool(const nlohmann::json &)>>;

// V1 is a flat ordered block list. Unknown types/properties are preserved; unknown envelope fields fail.
class JsonBlockCodec final : public Codec
{
public:
    static constexpr std::size_t MaxSourceBytes = 2 * 1024 * 1024;
    explicit JsonBlockCodec(BlockValidators validators = {});
    State parse(std::string source) const override;
    State apply(const State &, const std::vector<Edit> &) const override;

private:
    void validate(const BlockDocument &) const;
    BlockValidators validators_;
};
} // namespace foluma
