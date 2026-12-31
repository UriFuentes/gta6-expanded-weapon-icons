#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "game/memory_view.h"

// Looks through the game's widget trees for pictures of guns. Reads memory only, calls nothing
// of the game's, so it can run beside it. One thread.
class UiScan {
 public:
  using LogFn = std::function<void(const std::string&)>;
  using SaveFn = std::function<void(int number, const std::string& text)>;
  using Names = std::map<std::uint32_t, std::string>;
  UiScan(std::uintptr_t base, std::uint32_t imageSize, LogFn log, SaveFn save)
      : base_(base), imageSize_(imageSize), log_(std::move(log)), save_(std::move(save)) {}

  // `roots`: the top widgets of the trees. Logs where any of `names` turns up in a visible
  // widget, and saves a listing of the screen when much of it is new, when the gun in hand
  // changes, or when `asked`.
  void tick(const std::vector<std::uintptr_t>& roots, const Names& names, std::uint32_t inHand,
            bool asked, std::uint64_t nowMs);

 private:
  struct Shown {
    std::uintptr_t w;
    int depth;
    std::uint64_t place;  // the same for widgets of the same names in the same tree
  };
  std::vector<Shown> visible(const std::vector<std::uintptr_t>& roots, MemoryView& mem) const;
  std::vector<std::uintptr_t> childrenOf(std::uintptr_t w, MemoryView& mem) const;
  std::string describe(std::uintptr_t w, MemoryView& mem) const;
  std::string content(std::uintptr_t w, MemoryView& mem) const;
  std::uint32_t inImage(std::uintptr_t v) const {
    return v > base_ && v - base_ < imageSize_ ? static_cast<std::uint32_t>(v - base_) : 0;
  }
  void findNames(const Shown& s, const Names& names, MemoryView& mem);
  void snapshot(const std::vector<Shown>& all, const std::string& why, MemoryView& mem);

  std::uintptr_t base_;
  std::uint32_t imageSize_;
  LogFn log_;
  SaveFn save_;
  std::set<std::uint64_t> places_;  // seen in a listing
  std::set<std::uint64_t> matches_;
  std::size_t lastCount_ = 0;
  std::uint32_t lastInHand_ = 0;
  std::uint64_t inHandDueMs_ = 0;
  int snapshots_ = 0, automatic_ = 0, forGuns_ = 0;
};
