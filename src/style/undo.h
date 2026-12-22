#pragma once
// Snapshot undo/redo. The document (a style plus the model transform) is small,
// so storing whole copies is simpler and safer than recording commands.

#include <cstddef>
#include <utility>
#include <vector>

namespace style {

template <typename T>
class UndoStack {
public:
    explicit UndoStack(size_t limit = 200) : limit_(limit) {}

    // Records `before` as the state to return to; clears the redo history.
    void push(T before) {
        undo_.push_back(std::move(before));
        if (undo_.size() > limit_) undo_.erase(undo_.begin());
        redo_.clear();
    }
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }

    // Swap `current` with the previous/next snapshot. Return false if there is none.
    bool undo(T& current) { return step(undo_, redo_, current); }
    bool redo(T& current) { return step(redo_, undo_, current); }

    void clear() { undo_.clear(); redo_.clear(); }
    size_t undoCount() const { return undo_.size(); }

private:
    static bool step(std::vector<T>& from, std::vector<T>& to, T& current) {
        if (from.empty()) return false;
        to.push_back(std::move(current));
        current = std::move(from.back());
        from.pop_back();
        return true;
    }
    size_t limit_;
    std::vector<T> undo_, redo_;
};

}  // namespace style
