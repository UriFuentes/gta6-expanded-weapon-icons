#pragma once
#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <utility>

class PanelEdits {
 public:
  using Edit = std::function<bool()>;
  bool request(std::uintptr_t panel, std::uintptr_t picture, Edit edit) {
    std::lock_guard lock(mutex_);
    auto it = edits_.find(panel);
    if (it == edits_.end()) {
      if (edits_.size() >= 64) {
        const auto old = std::find_if(edits_.begin(), edits_.end(), [](const auto& entry) {
          return !entry.second.pending && !entry.second.running;
        });
        if (old == edits_.end()) return false;
        edits_.erase(old);
      }
      it = edits_.emplace(panel, Entry{picture, std::move(edit)}).first;
    } else {
      if (it->second.running) return true;
      if (it->second.picture != picture) it->second = Entry{picture, std::move(edit)};
      else if (it->second.attempts >= 3) return false;
    }
    it->second.pending = true;
    return true;
  }

  void apply(std::uintptr_t panel) {
    Edit edit;
    std::uintptr_t picture = 0;
    {
      std::lock_guard lock(mutex_);
      const auto it = edits_.find(panel);
      if (it == edits_.end() || !it->second.pending || it->second.running) return;
      auto& entry = it->second;
      entry.pending = false;
      entry.running = true;
      ++entry.attempts;
      picture = entry.picture;
      edit = entry.edit;
    }
    const bool done = edit();
    std::lock_guard lock(mutex_);
    const auto it = edits_.find(panel);
    if (it == edits_.end() || it->second.picture != picture) return;
    if (done) edits_.erase(it);
    else it->second.running = false;
  }

 private:
  struct Entry {
    std::uintptr_t picture;
    Edit edit;
    unsigned attempts = 0;
    bool pending = false, running = false;
  };
  std::mutex mutex_;
  std::map<std::uintptr_t, Entry> edits_;
};
