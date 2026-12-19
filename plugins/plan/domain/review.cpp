#include <algorithm>
#include <foluma/review.hpp>

namespace foluma
{
ReviewQueue::ReviewQueue(std::shared_ptr<Session> session, std::shared_ptr<const ReviewProvider> provider) :
    session_(std::move(session)), provider_(std::move(provider))
{
    if (!session_ || !provider_) {
        throw std::invalid_argument("ReviewQueue requires a Session and provider");
    }
}
ReviewStatus ReviewQueue::status(const ReviewProposal &proposal) const
{
    if (proposal.status == ReviewStatus::Pending && proposal.request.revision != session_->revision()) {
        return ReviewStatus::Stale;
    }
    return proposal.status;
}
Result ReviewQueue::request(const std::string &taskId, const std::string &comment, const std::string &quote)
{
    ReviewRequest request;
    if (auto result = prepare(taskId, comment, quote, request); !result) {
        return result;
    }
    try {
        auto after = provider_->proposeDescription(request);
        return submit(std::move(request), std::move(after));
    }
    catch (const std::exception &error) {
        return {false, error.what()};
    }
}
Result ReviewQueue::prepare(const std::string &taskId, const std::string &comment, const std::string &quote,
                            ReviewRequest &request) const
{
    try {
        if (!session_->editable()) {
            throw std::runtime_error("Review requires an editable document");
        }
        if (comment.empty() || comment.find_first_not_of(" \t\r\n") == std::string::npos || comment.size() > 4096 ||
            !validUtf8(comment)) {
            throw std::runtime_error("Comment requires 1–4096 bytes of UTF-8 text");
        }
        if (quote.size() > 65536 || !validUtf8(quote)) {
            throw std::runtime_error("Quote requires UTF-8 text within 64 KiB");
        }
        if (entries_.size() >= 100) {
            throw std::runtime_error("Review queue limit: 100 requests per document session");
        }
        const auto &state = session_->state();
        const auto &tasks = plan(state).tasks;
        const auto target = std::find_if(tasks.begin(), tasks.end(), [&](const Task &t) { return t.id == taskId; });
        if (target == tasks.end()) {
            throw std::runtime_error("Unknown review task: " + taskId);
        }
        request = {
            nextId_ + 1, session_->revision(), state.documentId, state.blockId, taskId, comment, target->description,
            quote};
        return {true, {}};
    }
    catch (const std::exception &error) {
        return {false, error.what()};
    }
}
Result ReviewQueue::submit(ReviewRequest request, std::string after)
{
    try {
        ReviewRequest current;
        if (auto result = prepare(request.taskId, request.comment, request.quote, current); !result) {
            return result;
        }
        if (request.revision != current.revision || request.documentId != current.documentId ||
            request.blockId != current.blockId || request.beforeDescription != current.beforeDescription) {
            return {false, "Review target changed; send a new request"};
        }
        request.id = current.id;
        if (after == request.beforeDescription || after.size() > 65536 || !validUtf8(after)) {
            throw std::runtime_error("Provider must propose a changed UTF-8 description within 64 KiB");
        }
        entries_.push_back({std::move(request), std::move(after), ReviewStatus::Pending});
        ++nextId_;
        return {true, {}};
    }
    catch (const std::exception &error) {
        return {false, error.what()};
    }
}
Result ReviewQueue::accept(std::uint64_t id)
{
    auto entry = std::find_if(entries_.begin(), entries_.end(), [&](const auto &p) { return p.request.id == id; });
    if (entry == entries_.end() || status(*entry) != ReviewStatus::Pending) {
        return {false, "Proposal is missing, resolved or stale; request a new proposal"};
    }
    const auto &request = entry->request;
    const auto &state = session_->state();
    if (!session_->editable() || request.documentId != state.documentId || request.blockId != state.blockId) {
        return {false, "Review document identity mismatch"};
    }
    const auto &tasks = plan(state).tasks;
    const auto task = std::find_if(tasks.begin(), tasks.end(), [&](const Task &t) { return t.id == request.taskId; });
    if (task == tasks.end() || task->description != request.beforeDescription) {
        return {false, "Review target changed"};
    }
    // Consume before notification so reentrant acceptance cannot apply the same proposal twice.
    entry->status = ReviewStatus::Accepted;
    const auto result = session_->execute(
        {{request.documentId, request.taskId, "description", entry->afterDescription}}, request.revision);
    if (!result || !result.changed) {
        entry->status = ReviewStatus::Pending;
    }
    return result;
}
Result ReviewQueue::reject(std::uint64_t id)
{
    auto entry = std::find_if(entries_.begin(), entries_.end(), [&](const auto &p) { return p.request.id == id; });
    if (entry == entries_.end() || (entry->status != ReviewStatus::Pending)) {
        return {false, "Proposal is missing or already resolved"};
    }
    entry->status = ReviewStatus::Rejected;
    return {true, {}};
}
} // namespace foluma
