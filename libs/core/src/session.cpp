#include <algorithm>
#include <foluma/session.hpp>
#include <limits>
#include <string_view>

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
State Session::applyChangeSet(const ChangeSet &set) const
{
    if (!std::ranges::all_of(set.replacements, [](const Edit &edit) { return edit.operation == "block.text"; }) ||
        std::ranges::any_of(set.operations, [](const Edit &edit) { return edit.operation.starts_with("block."); })) {
        throw std::invalid_argument("ChangeSet replacements use block.text; operations use domain IDs");
    }
    auto candidate = set.replacements.empty() ? state_ : codec_->apply(state_, set.replacements);
    for (const auto &operation : set.operations) {
        candidate = codec_->apply(candidate, {operation});
    }
    return candidate;
}
Result Session::previewChangeSet(const ChangeSet &set, std::uint64_t expected) const
{
    if (auto result = check(expected); !result) {
        return result;
    }
    try {
        return {applyChangeSet(set).source != state_.source, {}};
    }
    catch (const std::exception &error) {
        return {false, error.what()};
    }
}
Result Session::executeChangeSet(const ChangeSet &set, std::uint64_t expected)
{
    if (auto result = check(expected); !result) {
        return result;
    }
    try {
        return commit(applyChangeSet(set), set.replacements);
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
        return commit(codec_->apply(state_, edits), edits);
    }
    catch (const std::exception &error) {
        return {false, error.what()};
    }
}
const std::vector<std::string> &Session::touchedTextBlocks() const
{
    static const std::vector<std::string> none;
    return history_.empty() ? none : history_[lastChange_].touchedTextBlocks;
}
Result Session::commit(State candidate, const std::vector<Edit> &edits)
{
    if (candidate.source == state_.source) {
        return {};
    }
    // Ids never repeat in a session, also after undo, so a note cannot move to a newer block.
    const auto next = carryBlockIds(state_, candidate, std::max(nextBlockId_, state_.nextBlockId));
    // All allocations and validation precede the commit, including redo truncation.
    Change change = {state_, candidate, {}};
    for (const auto &edit : edits) {
        if (edit.operation == "block.text") {
            const auto block = std::ranges::find(state_.blocks, edit.targetId, &Block::id);
            const auto *text = std::get_if<std::string>(&edit.value);
            // A byte-identical replacement in a larger edit did not touch this block.
            if (block != state_.blocks.end() && text &&
                *text == std::string_view(state_.source).substr(block->begin, block->end - block->begin)) {
                continue;
            }
        }
        if (edit.operation == "block.text" || edit.operation == "block.extensionText" ||
            edit.operation == "block.remove") {
            change.touchedTextBlocks.push_back(edit.targetId);
        }
    }
    if (cursor_ == history_.capacity()) {
        history_.reserve(2 * cursor_ + 1);
    }
    history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(cursor_), history_.end());
    history_.push_back(std::move(change));
    state_ = std::move(candidate);
    nextBlockId_ = next;
    cursor_ = history_.size();
    lastChange_ = cursor_ - 1;
    ++revision_;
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
    lastChange_ = --cursor_;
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
    lastChange_ = cursor_++;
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
