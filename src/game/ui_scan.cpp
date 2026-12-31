#include "game/ui_scan.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <unordered_set>

#include "game/addresses.h"

namespace {

constexpr std::size_t kMaxWidgets = 8000;
constexpr std::size_t kMaxMatches = 300;
constexpr int kMaxAutomatic = 30, kMaxForGuns = 12, kMaxSnapshots = 60;
constexpr int kManyNew = 25;
constexpr std::uint64_t kSettleMs = 800;
// What is looked at: the widget past the layout data, what it points to, and one step on.
constexpr std::uint32_t kFrom = widget::kContent;
constexpr std::size_t kWidgetWords = (widget::kEnd - kFrom) / 4;
constexpr std::size_t kNextWords = 32, kLastWords = 24;

std::uint64_t mix(std::uint64_t h, std::uint64_t v) { return (h ^ v) * 1099511628211ull; }

std::string hex(std::uint32_t v) {
  char b[12];
  std::snprintf(b, sizeof b, "%X", v);
  return b;
}

std::uintptr_t pointerAt(const std::uint32_t* words) {
  const std::uint64_t v = words[0] | std::uint64_t{words[1]} << 32;
  return v % 8 == 0 && v > 0x10000 && v < 0x7FFFFFFF0000 ? v : 0;
}

}  // namespace

std::vector<std::uintptr_t> UiScan::childrenOf(std::uintptr_t w, MemoryView& mem) const {
  // Whatever class it is: only pointers to widgets that name this one as their parent count.
  const auto keep = [&](std::vector<std::uintptr_t>& v) {
    std::erase_if(v, [&](std::uintptr_t c) {
      std::uintptr_t p = 0;
      return !c || !mem.read(c + widget::kParent, p) || p != w;
    });
  };
  std::uint32_t count = 0;
  std::uintptr_t list = 0;
  std::vector<std::uintptr_t> v;
  if (mem.read(w + widget::kChildCount, count) && mem.read(w + widget::kChildren, list) && list &&
      count > 0 && count <= 512) {
    v.resize(count);
    if (!mem.copy(v.data(), list, v.size() * 8)) v.clear();
    keep(v);
  }
  if (v.empty()) {
    v.resize(3);
    if (!mem.copy(v.data(), w + widget::kContent, v.size() * 8)) v.clear();
    keep(v);
  }
  return v;
}

std::vector<UiScan::Shown> UiScan::visible(const std::vector<std::uintptr_t>& roots,
                                           MemoryView& mem) const {
  std::vector<Shown> out, todo;
  std::unordered_set<std::uintptr_t> seen;
  for (auto r = roots.rbegin(); r != roots.rend(); ++r) todo.push_back({*r, 0, 14695981039346656037ull});
  while (!todo.empty() && out.size() < kMaxWidgets) {
    Shown s = todo.back();
    todo.pop_back();
    std::uint8_t shown = 0;
    std::uint32_t name = 0;
    if (!seen.insert(s.w).second || !mem.read(s.w + widget::kShown, shown) || shown != 1 ||
        !mem.read(s.w + widget::kNameHash, name))
      continue;
    s.place = mix(s.place, name);
    out.push_back(s);
    auto kids = childrenOf(s.w, mem);
    std::ranges::reverse(kids);
    for (std::uintptr_t c : kids) todo.push_back({c, s.depth + 1, s.place});
  }
  return out;
}

std::string UiScan::describe(std::uintptr_t w, MemoryView& mem) const {
  std::uintptr_t table = 0;
  std::uint32_t name = 0;
  std::array<float, 2> size{}, pos{};
  std::int8_t opacity = -1;
  mem.read(w, table);
  mem.read(w + widget::kNameHash, name);
  mem.read(w + widget::kSize, size);
  mem.read(w + widget::kPosition, pos);
  mem.read(w + widget::kOpacity, opacity);
  char b[120];
  std::snprintf(b, sizeof b, "%07X/%08X %.0fx%.0f at %.0f,%.0f", inImage(table), name, size[0],
                size[1], pos[0], pos[1]);
  return opacity >= 0 && opacity < 100 ? b + (" " + std::to_string(opacity) + "%") : b;
}

// What a widget without children shows: its text, or its data with the objects it points to.
std::string UiScan::content(std::uintptr_t w, MemoryView& mem) const {
  std::uintptr_t table = 0, string = 0;
  mem.read(w, table);
  if (inImage(table) == rva::kTextVtable || inImage(table) == rva::kPagedTextVtable) {
    std::uint32_t label = 0;
    mem.read(w + widget::kLabel, label);
    std::string s;
    char c = 0;
    if (mem.read(w + widget::kString, string) && string)
      while (s.size() < 100 && mem.read(string + s.size(), c) && c) s += c;
    return string ? " \"" + s + "\"" : " label " + hex(label);
  }
  std::string out = " |";
  std::array<std::uint32_t, kWidgetWords> raw{};
  if (!mem.read(w + kFrom, raw)) return out;
  for (std::size_t i = 0; i < raw.size(); i += 2) {
    const std::uintptr_t p = pointerAt(&raw[i]);
    std::uintptr_t cls = 0;
    std::array<std::uint32_t, kNextWords> next{};
    if (p && !inImage(p) && mem.read(p, cls) && inImage(cls) && mem.read(p, next)) {
      out += " +" + hex(kFrom + static_cast<std::uint32_t>(i) * 4) + "=[" + hex(inImage(cls)) + ":";
      for (std::size_t k = 2; k < next.size(); ++k) out += ' ' + hex(next[k]);
      out += ']';
    } else if (inImage(p)) {
      out += " @" + hex(inImage(p));
    } else {
      out += ' ' + hex(raw[i]) + ' ' + hex(raw[i + 1]);
    }
  }
  return out;
}

void UiScan::findNames(const Shown& s, const Names& names, MemoryView& mem) {
  const auto check = [&](std::uint32_t v, const std::string& where) {
    const auto n = v ? names.find(v) : names.end();
    if (n == names.end() || matches_.size() >= kMaxMatches ||
        !matches_.insert(mix(mix(s.place, v), std::hash<std::string>{}(where))).second)
      return;
    std::string line = "picture? " + n->second + " at " + where + " of ";
    std::uintptr_t w = s.w;
    for (int i = 0; w && i < 14; ++i) {
      line += (i ? " < " : "") + describe(w, mem);
      if (!mem.read(w + widget::kParent, w)) break;
    }
    log_(line);
  };
  std::array<std::uint32_t, kWidgetWords> raw{};
  if (!mem.read(s.w + kFrom, raw)) return;
  for (std::size_t i = 0; i < raw.size(); ++i) {
    const std::string at = "+" + hex(kFrom + static_cast<std::uint32_t>(i) * 4);
    check(raw[i], at);
    const std::uintptr_t p = i % 2 ? 0 : pointerAt(&raw[i]);
    std::uintptr_t up = 0;
    std::array<std::uint32_t, kNextWords> next{};
    if (!p || inImage(p) || !mem.read(p, next)) continue;
    // Not into child widgets: those get their own turn.
    if (mem.read(p + widget::kParent, up) && up == s.w) continue;
    for (std::size_t k = 0; k < next.size(); ++k) {
      check(next[k], at + ">+" + hex(static_cast<std::uint32_t>(k) * 4));
      const std::uintptr_t q = k % 2 ? 0 : pointerAt(&next[k]);
      std::array<std::uint32_t, kLastWords> last{};
      if (!q || q == s.w || inImage(q) || !mem.read(q, last)) continue;
      if (mem.read(q + widget::kParent, up) && up == s.w) continue;
      for (std::size_t m = 0; m < last.size(); ++m)
        check(last[m], at + ">+" + hex(static_cast<std::uint32_t>(k) * 4) + ">+" +
                           hex(static_cast<std::uint32_t>(m) * 4));
    }
  }
}

void UiScan::snapshot(const std::vector<Shown>& all, const std::string& why, MemoryView& mem) {
  std::string text = why + "\r\n";
  for (std::size_t i = 0; i < all.size(); ++i) {
    places_.insert(all[i].place);
    text += std::string(static_cast<std::size_t>(all[i].depth) * 2, ' ') + describe(all[i].w, mem);
    if (i + 1 == all.size() || all[i + 1].depth <= all[i].depth) text += content(all[i].w, mem);
    text += "\r\n";
  }
  save_(++snapshots_, text);
  log_("snapshot " + std::to_string(snapshots_) + " (" + why + "): " + std::to_string(all.size()) +
       " widgets");
}

void UiScan::tick(const std::vector<std::uintptr_t>& roots, const Names& names,
                  std::uint32_t inHand, bool asked, std::uint64_t nowMs) {
  MemoryView mem;
  const auto all = visible(roots, mem);
  for (const Shown& s : all) findNames(s, names, mem);

  if (inHand != lastInHand_) inHandDueMs_ = nowMs + kSettleMs;  // the HUD needs a moment
  lastInHand_ = inHand;
  const auto fresh = std::ranges::count_if(all, [&](const Shown& s) { return !places_.contains(s.place); });
  // Twice about the same: whatever opened has finished opening.
  const bool settled = all.size() + 5 > lastCount_ && all.size() < lastCount_ + 5;
  lastCount_ = all.size();

  std::string why;
  if (asked) {
    why = "F9";
  } else if (inHandDueMs_ && nowMs >= inHandDueMs_) {
    inHandDueMs_ = 0;
    if (inHand && forGuns_ < kMaxForGuns) {
      ++forGuns_;
      const auto n = names.find(inHand);
      why = "in hand: " + (n == names.end() ? hex(inHand) : n->second);
    }
  } else if (settled && fresh >= kManyNew && automatic_ < kMaxAutomatic) {
    ++automatic_;
    why = std::to_string(fresh) + " new widgets";
  }
  if (!why.empty() && !all.empty() && snapshots_ < kMaxSnapshots) snapshot(all, why, mem);
}
