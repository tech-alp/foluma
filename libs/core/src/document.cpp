#include <foluma/document.hpp>
#include <map>
#include <string_view>

namespace foluma
{
std::uint64_t carryBlockIds(const State &before, State &after, std::uint64_t next)
{
    const auto text = [](const State &state, const Block &block) {
        return std::string_view(state.source).substr(block.begin, block.end - block.begin);
    };
    constexpr auto none = std::size_t(-1);
    std::vector<std::size_t> match(after.blocks.size(), none);
    std::vector<bool> used(before.blocks.size());
    // 1. Unchanged text keeps its id, also after a move. Equal texts pair in document order.
    std::multimap<std::string_view, std::size_t> pool;
    for (std::size_t i = 0; i < before.blocks.size(); ++i) {
        pool.emplace(text(before, before.blocks[i]), i);
    }
    for (std::size_t j = 0; j < after.blocks.size(); ++j) {
        if (const auto it = pool.find(text(after, after.blocks[j])); it != pool.end()) {
            match[j] = it->second;
            used[it->second] = true;
            pool.erase(it);
        }
    }
    // 2. An edited block takes the free id between its matched neighbours.
    std::size_t floor = 0;
    for (std::size_t j = 0; j < after.blocks.size(); ++j) {
        if (match[j] != none) {
            floor = match[j] + 1;
            continue;
        }
        auto ceiling = before.blocks.size();
        for (auto k = j + 1; k < after.blocks.size(); ++k) {
            if (match[k] != none) {
                ceiling = match[k];
                break;
            }
        }
        for (auto i = floor; i < ceiling; ++i) {
            if (!used[i] && before.blocks[i].type == after.blocks[j].type) {
                match[j] = i;
                used[i] = true;
                floor = i + 1;
                break;
            }
        }
    }
    for (std::size_t j = 0; j < after.blocks.size(); ++j) {
        after.blocks[j].id = match[j] != none ? before.blocks[match[j]].id : "b" + std::to_string(next++);
    }
    after.nextBlockId = next;
    return next;
}
} // namespace foluma
