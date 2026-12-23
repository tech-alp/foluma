#include <algorithm>
#include <foluma/document.hpp>
#include <iterator>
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
    // 0. What is the same from both ends stays as it is, so typing a text that another block has moves no id.
    const auto same = [&](std::size_t i, std::size_t j) {
        return before.blocks[i].type == after.blocks[j].type &&
               text(before, before.blocks[i]) == text(after, after.blocks[j]);
    };
    const auto keep = [&](std::size_t i, std::size_t j) {
        match[j] = i;
        used[i] = true;
    };
    const auto shorter = std::min(before.blocks.size(), after.blocks.size());
    std::size_t head = 0;
    for (; head < shorter && same(head, head); ++head) {
        keep(head, head);
    }
    for (std::size_t tail = 1; tail <= shorter - head; ++tail) {
        const auto i = before.blocks.size() - tail;
        const auto j = after.blocks.size() - tail;
        if (!same(i, j)) {
            break;
        }
        keep(i, j);
    }
    // 1. Unchanged text keeps its id, also after a move. Equal texts pair in document order.
    std::multimap<std::string_view, std::size_t> pool;
    // Empty paragraphs all read the same, so step 2 matches them by their place.
    for (std::size_t i = 0; i < before.blocks.size(); ++i) {
        if (!used[i] && before.blocks[i].begin != before.blocks[i].end) {
            pool.emplace(text(before, before.blocks[i]), i);
        }
    }
    for (std::size_t j = 0; j < after.blocks.size(); ++j) {
        if (match[j] != none) {
            continue;
        }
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
        auto end = j + 1;
        while (end < after.blocks.size() && match[end] == none) {
            ++end;
        }
        const auto ceiling = end < after.blocks.size() ? match[end] : before.blocks.size();
        std::vector<std::size_t> open;
        for (auto i = floor; i < ceiling; ++i) {
            if (!used[i]) {
                open.push_back(i);
            }
        }
        std::vector<std::size_t> free;
        // As many blocks as before: each is the one in its place, also with a new type ("- " makes a list).
        if (open.size() == end - j) {
            free.push_back(open.front());
        }
        else {
            std::ranges::copy_if(open, std::back_inserter(free),
                                 [&](std::size_t i) { return before.blocks[i].type == after.blocks[j].type; });
        }
        if (free.empty()) {
            continue;
        }
        // When blocks went away here, an empty paragraph is one that was empty, not a removed one.
        const auto empty = [](const Block &block) { return block.begin == block.end; };
        auto pick = free.begin();
        if (empty(after.blocks[j]) && free.size() > end - j) {
            pick = std::ranges::find_if(free, [&](std::size_t i) { return empty(before.blocks[i]); });
            pick = pick == free.end() ? free.begin() : pick;
        }
        match[j] = *pick;
        used[*pick] = true;
        floor = *pick + 1;
    }
    for (std::size_t j = 0; j < after.blocks.size(); ++j) {
        after.blocks[j].id = match[j] != none ? before.blocks[match[j]].id : "b" + std::to_string(next++);
    }
    after.nextBlockId = next;
    return next;
}
} // namespace foluma
