#pragma once

#include <foluma/plan.hpp>
#include <foluma/session.hpp>

namespace foluma
{
struct ReviewRequest
{
    std::uint64_t id = 0, revision = 0;
    std::string documentId, blockId, taskId, comment, beforeDescription;
    std::string quote;
};
// A host supplies this bridge. It cannot mutate a Session or choose a different field/target.
class ReviewProvider
{
public:
    virtual ~ReviewProvider() = default;
    virtual std::string proposeDescription(const ReviewRequest &) const = 0;
};
enum class ReviewStatus
{
    Pending,
    Accepted,
    Rejected,
    Stale,
};
struct ReviewProposal
{
    ReviewRequest request;
    std::string afterDescription;
    ReviewStatus status = ReviewStatus::Pending;
};
class ReviewQueue
{
public:
    ReviewQueue(std::shared_ptr<Session>, std::shared_ptr<const ReviewProvider>);
    Result request(const std::string &taskId, const std::string &comment, const std::string &quote = {});
    Result prepare(const std::string &taskId, const std::string &comment, const std::string &quote,
                   ReviewRequest &request) const;
    Result submit(ReviewRequest request, std::string after);
    Result accept(std::uint64_t id);
    Result reject(std::uint64_t id);
    const std::vector<ReviewProposal> &entries() const { return entries_; }
    ReviewStatus status(const ReviewProposal &) const;

private:
    std::shared_ptr<Session> session_;
    std::shared_ptr<const ReviewProvider> provider_;
    std::vector<ReviewProposal> entries_;
    std::uint64_t nextId_ = 0;
};
} // namespace foluma
