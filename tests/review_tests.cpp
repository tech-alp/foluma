#include "test_helpers.hpp"
#include <catch2/catch_test_macros.hpp>
#include <foluma/review.hpp>
#include <regex>

using namespace foluma;
namespace
{
class FixedProvider final : public ReviewProvider
{
public:
    std::string proposeDescription(const ReviewRequest &r) const override
    {
        return r.beforeDescription + "\nÖrnek kabul ölçütü.\n\n";
    }
};
std::shared_ptr<const ReviewProvider> provider()
{
    return std::make_shared<FixedProvider>();
}
} // namespace
TEST_CASE("Reviews bind persistent IDs and snapshots without changing the document", "[review]")
{
    auto session = std::make_shared<Session>(planCodec(), fixture());
    const auto before = session->snapshot();
    ReviewQueue queue(session, provider());
    REQUIRE_FALSE(queue.request("missing", "comment"));
    REQUIRE_FALSE(queue.request("a", "   "));
    REQUIRE_FALSE(queue.request("a", std::string(4097, 'x')));
    REQUIRE_FALSE(queue.request("a", std::string("bad\0text", 8)));
    REQUIRE(queue.entries().empty());
    REQUIRE(queue.request("b", "Yorumu anlamış gibi davranma"));
    const auto &r = queue.entries().front().request;
    REQUIRE(r.documentId == session->state().documentId);
    REQUIRE(r.blockId == session->state().blockId);
    REQUIRE(r.taskId == "b");
    REQUIRE(r.revision == before.revision);
    REQUIRE(r.beforeDescription == plan(session->state()).tasks[1].description);
    REQUIRE(r.quote.empty());
    REQUIRE(session->snapshot().source == before.source);
    REQUIRE(session->revision() == 0);
    REQUIRE_FALSE(session->dirty());
    REQUIRE_FALSE(session->canUndo());
}
TEST_CASE("Provider receives the selected passage separately from the comment", "[review]")
{
    class QuotedProvider final : public ReviewProvider
    {
    public:
        std::string proposeDescription(const ReviewRequest &r) const override
        {
            return r.beforeDescription + r.quote + "\n";
        }
    };
    auto session = std::make_shared<Session>(planCodec(), fixture());
    ReviewQueue queue(session, std::make_shared<QuotedProvider>());
    REQUIRE_FALSE(queue.request("a", "comment", "\xff"));
    REQUIRE_FALSE(queue.request("a", "comment", std::string(65537, 'x')));
    REQUIRE(queue.entries().empty());
    const std::string quote = "Türkçe 🧪\n  satır";
    REQUIRE(queue.request("a", "comment", quote));
    const auto &proposal = queue.entries().front();
    REQUIRE(proposal.request.comment == "comment");
    REQUIRE(proposal.request.quote == quote);
    REQUIRE(proposal.afterDescription == proposal.request.beforeDescription + quote + "\n");
    REQUIRE(session->state().source == fixture());
}
TEST_CASE("Accept is a single targeted command with exact undo and redo", "[review]")
{
    auto session = std::make_shared<Session>(planCodec(), fixture());
    auto before = session->state().source;
    const auto task = plan(session->state()).tasks[1];
    ReviewQueue queue(session, provider());
    REQUIRE(queue.request("b", "comment"));
    const auto proposal = queue.entries().front();
    int notifications = 0;
    session->subscribe([&] { ++notifications; });
    REQUIRE(queue.accept(proposal.request.id).changed);
    REQUIRE(notifications == 1);
    auto after = session->state().source;
    REQUIRE(after ==
            before.substr(0, task.descriptionBegin) + proposal.afterDescription + before.substr(task.descriptionEnd));
    REQUIRE(plan(session->state()).tasks[0].description == plan(planCodec()->parse(before)).tasks[0].description);
    REQUIRE(session->revision() == 1);
    REQUIRE(queue.status(queue.entries()[0]) == ReviewStatus::Accepted);
    REQUIRE_FALSE(queue.accept(proposal.request.id));
    REQUIRE(session->undo(1));
    REQUIRE(session->state().source == before);
    REQUIRE_FALSE(session->canUndo());
    REQUIRE(session->redo(2));
    REQUIRE(session->state().source == after);
    REQUIRE_FALSE(session->canRedo());
}
TEST_CASE("Reject and stale revisions cannot apply even after undo", "[review]")
{
    auto session = std::make_shared<Session>(planCodec(), fixture());
    ReviewQueue queue(session, provider());
    REQUIRE(queue.request("a", "reject"));
    REQUIRE(queue.reject(1));
    REQUIRE_FALSE(queue.accept(1));
    REQUIRE(session->revision() == 0);
    REQUIRE_FALSE(session->dirty());
    REQUIRE(queue.request("b", "stale"));
    REQUIRE(session->execute({{session->state().documentId, "a", "note", std::string("user edit")}}, 0));
    auto changed = session->state().source;
    REQUIRE(queue.status(queue.entries()[1]) == ReviewStatus::Stale);
    REQUIRE_FALSE(queue.accept(2));
    REQUIRE(session->state().source == changed);
    REQUIRE(session->undo(1));
    REQUIRE_FALSE(queue.accept(2));
    REQUIRE(queue.reject(2));
    REQUIRE(session->revision() == 2);
    REQUIRE(queue.status(queue.entries()[1]) == ReviewStatus::Rejected);
}
TEST_CASE("Description commands validate structure atomically and preserve CRLF BOM bytes", "[review]")
{
    auto source = fixture();
    SECTION("original") {}
    SECTION("CRLF and BOM")
    {
        std::string crlf = "\xef\xbb\xbf";
        for (char c : source) {
            if (c == '\n') {
                crlf += '\r';
            }
            crlf += c;
        }
        source = crlf;
    }
    Session session(planCodec(), source);
    REQUIRE(session.editable());
    const auto target = plan(session.state()).tasks[0];
    const std::string eol = source.find("\r\n") != std::string::npos ? "\r\n" : "\n";
    auto description = target.description + eol + "Türkçe 🧪" + eol + eol;
    REQUIRE(session.execute({{session.state().documentId, "a", "description", description}}, 0));
    REQUIRE(session.state().source ==
            source.substr(0, target.descriptionBegin) + description + source.substr(target.descriptionEnd));
    REQUIRE(session.undo(1));
    const auto doc = session.state().documentId;
    for (auto bad : {std::string("## Intrusion\n<!-- foluma-task:b -->\n\n"), std::string(65537, 'x'),
                     std::string("no newline"), std::string("\xff\n")}) {
        REQUIRE_FALSE(
            session.execute({{doc, "a", "note", std::string("must roll back")}, {doc, "a", "description", bad}}, 2));
        REQUIRE(session.state().source == source);
        REQUIRE(session.revision() == 2);
    }
    REQUIRE_FALSE(session.execute({{"wrong-document", "a", "description", description}}, 2));
    REQUIRE_FALSE(session.execute({{doc, "missing", "description", description}}, 2));
}
TEST_CASE("Independent document sessions never inherit a review queue", "[review]")
{
    auto a = std::make_shared<Session>(planCodec(), fixture());
    ReviewQueue first(a, provider());
    REQUIRE(first.request("a", "belongs to first session"));
    auto b = std::make_shared<Session>(planCodec(), fixture());
    ReviewQueue second(b, provider());
    REQUIRE(second.entries().empty());
    REQUIRE_FALSE(second.accept(1));
    REQUIRE(b->revision() == 0);
    REQUIRE(a->revision() == 0);
}
TEST_CASE("Provider failures and malformed proposals preserve user content", "[review]")
{
    class BadProvider final : public ReviewProvider
    {
    public:
        enum Mode
        {
            Throws,
            InvalidUtf8,
            Unchanged,
            Structure,
        } mode = Throws;
        std::string proposeDescription(const ReviewRequest &r) const override
        {
            if (mode == Throws) {
                throw std::runtime_error("sample provider unavailable");
            }
            if (mode == InvalidUtf8) {
                return "\xff\n";
            }
            if (mode == Unchanged) {
                return r.beforeDescription;
            }
            return "## Changed section\n<!-- foluma-task:b -->\n\n";
        }
    };
    auto session = std::make_shared<Session>(planCodec(), fixture());
    auto bad = std::make_shared<BadProvider>();
    ReviewQueue queue(session, bad);
    for (auto mode : {BadProvider::Throws, BadProvider::InvalidUtf8, BadProvider::Unchanged}) {
        bad->mode = mode;
        REQUIRE_FALSE(queue.request("a", "keep the comment"));
        REQUIRE(queue.entries().empty());
    }
    bad->mode = BadProvider::Structure;
    REQUIRE(queue.request("a", "must not change task identity"));
    REQUIRE_FALSE(queue.accept(1));
    REQUIRE(queue.status(queue.entries()[0]) == ReviewStatus::Pending);
    REQUIRE(session->state().source == fixture());
    REQUIRE(session->revision() == 0);
    REQUIRE_FALSE(session->canUndo());
    REQUIRE_FALSE(session->dirty());
}
TEST_CASE("Empty EOF task descriptions round trip across terminal newline variants", "[review][review-eof]")
{
    for (const bool bom : {false, true}) {
        for (const std::string eol : {std::string("\n"), std::string("\r\n")}) {
            for (const int trailingLines : {0, 1, 2}) {
                INFO("BOM=" << bom << " CRLF=" << (eol == "\r\n") << " terminal lines=" << trailingLines);
                auto source = fixture();
                source.erase(source.find("\n\nİkinci açıklama."));
                if (eol == "\r\n") {
                    source = std::regex_replace(source, std::regex("\n"), "\r\n");
                }
                if (bom) {
                    source.insert(0, "\xef\xbb\xbf");
                }
                for (int i = 0; i < trailingLines; ++i) {
                    source += eol;
                }
                auto session = std::make_shared<Session>(planCodec(), source);
                REQUIRE(session->editable());
                ReviewQueue queue(session, provider());
                REQUIRE(queue.request("b", "EOF description"));
                const auto proposal = queue.entries()[0];
                REQUIRE(session->state().source == source);
                const auto result = queue.accept(1);
                REQUIRE(result.error.empty());
                REQUIRE(result.changed);
                const auto after = session->state().source;
                const auto separator = trailingLines == 0 ? eol : std::string{};
                const auto target = plan(planCodec()->parse(source)).tasks[1];
                REQUIRE(after == source.substr(0, target.descriptionBegin) + separator + proposal.afterDescription);
                REQUIRE(plan(session->state()).tasks[1].id == "b");
                REQUIRE(plan(session->state()).tasks[1].description == proposal.afterDescription);
                REQUIRE(session->revision() == 1);
                REQUIRE(session->undo(1));
                REQUIRE(session->state().source == source);
                REQUIRE_FALSE(session->canUndo());
                REQUIRE(session->redo(2));
                REQUIRE(session->state().source == after);
            }
        }
    }
}

TEST_CASE("An asynchronous review cannot stage a reply after the plan revision changes", "[review]")
{
    auto session = std::make_shared<Session>(planCodec(), fixture());
    ReviewQueue queue(session, provider());
    ReviewRequest waiting;
    REQUIRE(queue.prepare("a", "Check failure paths", "", waiting));
    REQUIRE(queue.entries().empty());
    REQUIRE(session->execute({{waiting.documentId, "a", "description", "Updated plan.\n\n"}}, waiting.revision));
    REQUIRE_FALSE(queue.submit(waiting, "Old suggestion.\n\n"));
    REQUIRE(queue.entries().empty());
}
