#pragma once

#include <foluma/document.hpp>
#include <optional>
#include <string_view>

namespace foluma
{
// Domain IDs identify whole sections. A text block without a domain ID identifies itself by
// its exact Markdown in a scope; it is never matched to one of several equal candidates.
enum class AnchorKind
{
    Section,
    Text,
};
struct PersistentAnchor
{
    AnchorKind kind;
    std::string documentKey, documentId, documentType, sourceBlockId;
    std::string sectionId, blockType, markdown;
    std::uint64_t capturedRevision{};
};
std::optional<PersistentAnchor> captureAnchor(const State &, std::string_view documentKey, std::string_view blockId,
                                              std::uint64_t revision, AnchorKind);
const Block *resolveAnchor(const State &, std::string_view documentKey, const PersistentAnchor &);
} // namespace foluma
