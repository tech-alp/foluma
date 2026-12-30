#pragma once

#include <foluma/document.hpp>
#include <functional>
#include <map>

namespace foluma
{
struct Snapshot
{
    std::string source;
    std::uint64_t revision;
};
class Session
{
public:
    Session(std::shared_ptr<const Codec>, std::string);
    const State &state() const { return state_; }
    std::uint64_t revision() const { return revision_; }
    const std::string &diagnostic() const { return diagnostic_; }
    bool editable() const { return diagnostic_.empty(); }
    bool dirty() const { return state_.source != savedSource_; }
    bool canUndo() const { return cursor_ > 0; }
    bool canRedo() const { return cursor_ < history_.size(); }
    Result preview(const std::vector<Edit> &, std::uint64_t expectedRevision) const;
    Result execute(const std::vector<Edit> &, std::uint64_t expectedRevision);
    Result previewChangeSet(const ChangeSet &, std::uint64_t expectedRevision) const;
    // Explicit text targets of the last revision change, including undo/redo.
    const std::vector<std::string> &touchedTextBlocks() const;
    Result executeChangeSet(const ChangeSet &, std::uint64_t expectedRevision);
    Result undo(std::uint64_t expectedRevision);
    Result redo(std::uint64_t expectedRevision);
    Snapshot snapshot() const { return {state_.source, revision_}; }
    void markSaved(const Snapshot &);
    std::size_t subscribe(std::function<void()>);
    void unsubscribe(std::size_t);

private:
    void notify() noexcept;
    Result check(std::uint64_t) const;
    State applyChangeSet(const ChangeSet &) const;
    Result commit(State, const std::vector<Edit> &);
    struct Change
    {
        State before, after;
        std::vector<std::string> touchedTextBlocks;
    };
    std::shared_ptr<const Codec> codec_;
    State state_;
    std::string diagnostic_, savedSource_;
    std::uint64_t revision_ = 0, nextBlockId_ = 0;
    bool notifying_ = false;
    std::vector<Change> history_;
    std::size_t cursor_ = 0, lastChange_ = 0, nextObserver_ = 0;
    std::map<std::size_t, std::function<void()>> observers_;
};
} // namespace foluma
