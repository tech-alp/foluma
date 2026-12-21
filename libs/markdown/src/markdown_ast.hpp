#pragma once

#include <cmark-gfm-core-extensions.h>
#include <memory>
#include <string_view>

namespace foluma
{
inline std::unique_ptr<cmark_node, decltype(&cmark_node_free)> parseMarkdownAst(std::string_view source,
                                                                                bool taskLists = false)
{
    static const auto table = [] {
        cmark_gfm_core_extensions_ensure_registered();
        return cmark_find_syntax_extension("table");
    }();
    std::unique_ptr<cmark_parser, decltype(&cmark_parser_free)> parser(cmark_parser_new(CMARK_OPT_VALIDATE_UTF8),
                                                                       cmark_parser_free);
    if (table) {
        cmark_parser_attach_syntax_extension(parser.get(), table);
    }
    if (taskLists) {
        if (auto extension = cmark_find_syntax_extension("tasklist")) {
            cmark_parser_attach_syntax_extension(parser.get(), extension);
        }
    }
    cmark_parser_feed(parser.get(), source.data(), source.size());
    return {cmark_parser_finish(parser.get()), cmark_node_free};
}
} // namespace foluma
