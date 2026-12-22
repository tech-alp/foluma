#include <foluma/session.hpp>
#include <algorithm>
#include <limits>

namespace foluma
{
Session::Session(std::shared_ptr<const Codec> codec, std::string source) :
    codec_(std::move(codec)), savedSource_(source)
{
    state_.source = source;
    try {
        if (!codec_) {
            throw std::runtime_error("Missing document codec");
        }
        state_ = codec_->parse(std::move(source));
    }
    catch (const std::exception &error) {
        diagnostic_ = error.what();
    }
}
Result Session::check(std::uint64_t expected) const
{
    if (notifying_) {
        return {false, "Commands cannot run from an observer callback"};
    }
    if (expected != revision_) {
        return {false, "Revision conflict"};
    }
    if (!editable()) {
        return {false, "Document is read-only: " + diagnostic_};
    }
    if (revision_ == std::numeric_limits<std::uint64_t>::max()) {
        return {false, "Revision exhausted"};
    }
    return {};
}
Result Session::preview(const std::vector<Edit> &edits, std::uint64_t expected) const
{
    if (auto result = check(expected); !result) {
        return result;
    }
    try {
        return {codec_->apply(state_, edits).source != state_.source, {}};
    }
    catch (const std::exception &error) {
        return {false, error.what()};
    }
}
Result Session::execute(const std::vector<Edit> &edits, std::uint64_t expected)
{
    if (auto result = check(expected); !result) {
        return result;
    }
    try {
        auto candidate = codec_->apply(state_, edits);
        if (candidate.source == state_.source) {
            return {};
        }
        // Ids never repeat in a session, also after undo, so a note cannot move to a newer block.
        nextBlockId_ = carryBlockIds(state_, candidate, std::max(nextBlockId_, state_.nextBlockId));
        // All allocations and validation precede the commit, including redo truncation.
        Change change{state_, candidate};
        if (cursor_ == history_.capacity()) {
            history_.reserve(2 * cursor_ + 1);
        }
        history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(cursor_), history_.end());
        history_.push_back(std::move(change));
        state_ = std::move(candidate);
        cursor_ = history_.size();
        ++revision_;
    }
    catch (const std::exception &error) {
        return {false, error.what()};
    }
    notify();
    return {true, {}};
}
Result Session::undo(std::uint64_t expected)
{
    if (auto result = check(expected); !result) {
        return result;
    }
    if (!canUndo()) {
        return {false, "Nothing to undo"};
    }
    auto candidate = history_[cursor_ - 1].before;
    state_ = std::move(candidate);
    --cursor_;
    ++revision_;
    notify();
    return {true, {}};
}
Result Session::redo(std::uint64_t expected)
{
    if (auto result = check(expected); !result) {
        return result;
    }
    if (!canRedo()) {
        return {false, "Nothing to redo"};
    }
    auto candidate = history_[cursor_].after;
    state_ = std::move(candidate);
    ++cursor_;
    ++revision_;
    notify();
    return {true, {}};
}
void Session::markSaved(const Snapshot &snapshot)
{
    const bool wasDirty = dirty();
    savedSource_ = snapshot.source;
    if (wasDirty != dirty()) {
        notify();
    }
}
std::size_t Session::subscribe(std::function<void()> callback)
{
    observers_[++nextObserver_] = std::move(callback);
    return nextObserver_;
}
void Session::unsubscribe(std::size_t id)
{
    observers_.erase(id);
}
void Session::notify() noexcept
{
    const bool enclosingNotification = notifying_;
    notifying_ = true;
    try {
        const auto callbacks = observers_;
        for (const auto &[id, callback] : callbacks) {
            if (!observers_.contains(id)) {
                continue;
            }
            try {
                callback();
            }
            catch (...) { /* Observer failures cannot roll back a committed document. */
            }
        }
    }
    catch (...) {
    }
    notifying_ = enclosingNotification;
}
} // namespace foluma
