#include <algorithm>
#include <foluma/anchor.hpp>

namespace foluma
{
namespace
{
std::string_view textOf(const State &state, const Block &block)
{
    return std::string_view(state.source).substr(block.begin, block.end - block.begin);
}
} // namespace
const Block *resolveAnchor(const State &state, std::string_view key, const PersistentAnchor &anchor)
{
    if (key.empty() || key != anchor.documentKey || state.documentId != anchor.documentId ||
        state.type != anchor.documentType || state.blockId != anchor.sourceBlockId) {
        return nullptr;
    }
    const Block *result = nullptr;
    for (const auto &block : state.blocks) {
        if (block.taskId != anchor.sectionId) {
            continue;
        }
        const bool matches =
            anchor.kind == AnchorKind::Section
                ? block.type == "task" && !anchor.sectionId.empty()
                : block.type == anchor.blockType && !anchor.markdown.empty() && textOf(state, block) == anchor.markdown;
        if (matches) {
            if (result) {
                return nullptr;
            }
            result = &block;
        }
    }
    return result;
}
std::optional<PersistentAnchor> captureAnchor(const State &state, std::string_view key, std::string_view blockId,
                                              std::uint64_t revision, AnchorKind kind)
{
    const auto block = std::ranges::find(state.blocks, blockId, &Block::id);
    if (block == state.blocks.end()) {
        return {};
    }
    PersistentAnchor anchor{kind,
                            std::string(key),
                            state.documentId,
                            state.type,
                            state.blockId,
                            block->taskId,
                            kind == AnchorKind::Text ? block->type : std::string{},
                            kind == AnchorKind::Text ? std::string(textOf(state, *block)) : std::string{},
                            revision};
    if (const auto *target = resolveAnchor(state, key, anchor);
        !target || (kind == AnchorKind::Text && target != &*block)) {
        return {};
    }
    return anchor;
}
} // namespace foluma
