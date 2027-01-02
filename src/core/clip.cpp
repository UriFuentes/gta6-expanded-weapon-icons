#include "core/clip.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace clip {
namespace {

constexpr int kRows = 64;
constexpr double kLeastArea = 1.5;  // smaller bits are not worth drawing

double area(const Ring& r) {
  double a = 0;
  for (std::size_t i = 0, j = r.size() - 1; i < r.size(); j = i++) a += r[j].x * r[i].y - r[i].x * r[j].y;
  return a / 2;
}
double area(const Shape& s) {
  double a = 0;
  for (const Ring& r : s)
    if (!r.empty()) a += area(r);
  return a;
}
// > 0: c is on the one side of a-b, < 0: on the other.
double side(Point a, Point b, Point c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }

// How often a shape goes round a point, by one of its edges.
int turn(Point a, Point b, Point p) {
  if ((a.y > p.y) == (b.y > p.y) || p.x >= (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) return 0;
  return b.y > a.y ? 1 : -1;
}

// Where an outline of the one crosses one of the other.
struct Crossing {
  Point p;
  std::uint32_t ring[2], edge[2];  // 0: the shape that is cut, 1: the region
  double along[2];
  bool enters;  // the cut shape goes into the region here
  // Where to go on from here: along the cut shape from where it enters, along the region from where
  // the shape leaves it.
  std::uint32_t to = 0;
  bool backwards = false;
  bool used = false;
};

// The points of a ring between two crossings of it.
void walk(const Ring& r, const Crossing& from, const Crossing& to, int w, bool backwards, Ring& out) {
  const auto n = static_cast<std::uint32_t>(r.size());
  const std::uint32_t a = from.edge[w], b = to.edge[w];
  std::uint32_t steps = (backwards ? a + n - b : b + n - a) % n;
  if (!steps && (backwards ? to.along[w] > from.along[w] : to.along[w] < from.along[w])) steps = n;
  for (std::uint32_t i = 0; i < steps; ++i) out.push_back(r[backwards ? (a + n - i) % n : (a + 1 + i) % n]);
}

}  // namespace

Region::Region(Shape shape) : shape_(std::move(shape)), box_{1e9, 1e9, -1e9, -1e9} {
  std::erase_if(shape_, [](const Ring& r) { return r.size() < 3; });
  for (const Ring& r : shape_)
    for (const Point& p : r)
      box_ = {std::min(box_.x0, p.x), std::min(box_.y0, p.y), std::max(box_.x1, p.x), std::max(box_.y1, p.y)};
  positive_ = area(shape_) > 0;
  rows_.resize(kRows);
  if (shape_.empty()) return;
  rowHeight_ = std::max((box_.y1 - box_.y0) / kRows, 1e-6);
  for (std::uint32_t i = 0; i < shape_.size(); ++i) {
    const Ring& r = shape_[i];
    for (std::uint32_t k = 0; k < r.size(); ++k) {
      const auto [low, high] = std::minmax(r[k].y, r[(k + 1) % r.size()].y);
      for (int q = row(low); q <= row(high); ++q) rows_[static_cast<std::size_t>(q)].push_back({i, k});
    }
  }
}

int Region::row(double y) const {
  return static_cast<int>(std::clamp((y - box_.y0) / rowHeight_, 0.0, static_cast<double>(kRows - 1)));
}

int Region::turns(Point p) const {
  if (p.x < box_.x0 || p.x > box_.x1 || p.y < box_.y0 || p.y > box_.y1) return 0;
  int n = 0;
  for (const Edge& e : rows_[static_cast<std::size_t>(row(p.y))]) {
    const Ring& r = shape_[e.ring];
    n += turn(r[e.at], r[(e.at + 1) % r.size()], p);
  }
  return positive_ ? n : -n;
}

void Region::cut(const Shape& s, double dx, double dy, Shape& out) const {
  // The rings that come near the region, running the same ways as its own.
  Shape mine;
  const bool other = (area(s) > 0) != positive_;
  for (const Ring& r : s) {
    if (r.size() < 3) continue;
    Box b{1e9, 1e9, -1e9, -1e9};
    for (const Point& p : r)
      b = {std::min(b.x0, p.x + dx), std::min(b.y0, p.y + dy), std::max(b.x1, p.x + dx), std::max(b.y1, p.y + dy)};
    if (b.x0 > box_.x1 || b.x1 < box_.x0 || b.y0 > box_.y1 || b.y1 < box_.y0) continue;
    Ring& m = mine.emplace_back(r);
    for (Point& p : m) p.x += dx, p.y += dy;
    if (other) std::ranges::reverse(m);
  }
  if (mine.empty() || shape_.empty()) return;

  std::vector<Crossing> x;
  for (std::uint32_t i = 0; i < mine.size(); ++i) {
    const Ring& r = mine[i];
    for (std::uint32_t k = 0; k < r.size(); ++k) {
      const Point a = r[k], b = r[(k + 1) % r.size()];
      const auto [xl, xh] = std::minmax(a.x, b.x);
      const auto [yl, yh] = std::minmax(a.y, b.y);
      if (xl > box_.x1 || xh < box_.x0 || yl > box_.y1 || yh < box_.y0) continue;
      const int first = row(yl), last = row(yh);
      for (int q = first; q <= last; ++q)
        for (const Edge& e : rows_[static_cast<std::size_t>(q)]) {
          const Ring& o = shape_[e.ring];
          const Point c = o[e.at], d = o[(e.at + 1) % o.size()];
          if (std::max(c.x, d.x) < xl || std::min(c.x, d.x) > xh) continue;
          if (q != std::max(first, row(std::min(c.y, d.y)))) continue;  // seen in an earlier strip
          const double sc = side(a, b, c), sd = side(a, b, d), sa = side(c, d, a), sb = side(c, d, b);
          if ((sc > 0) == (sd > 0) || (sa > 0) == (sb > 0)) continue;
          const double t = sa / (sa - sb), u = sc / (sc - sd);
          x.push_back({{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}, {i, e.ring}, {k, e.at}, {t, u},
                       (sb > 0) == positive_});
        }
    }
  }

  const auto add = [&](Ring&& r) {
    if (r.size() >= 3 && std::abs(area(r)) >= kLeastArea) out.push_back(std::move(r));
  };
  // Outlines simplified for drawing may cross themselves here and there, so each way in is paired
  // with its way out by counting: inside the other shape is where the count is not zero.
  std::vector<std::uint32_t> order(x.size()), open;
  std::vector<int> count;
  for (int w = 0; w < 2; ++w) {
    for (std::uint32_t i = 0; i < order.size(); ++i) order[i] = i;
    std::ranges::sort(order, [&](std::uint32_t a, std::uint32_t b) {
      const Crossing &p = x[a], &q = x[b];
      if (p.ring[w] != q.ring[w]) return p.ring[w] < q.ring[w];
      return p.edge[w] != q.edge[w] ? p.edge[w] < q.edge[w] : p.along[w] < q.along[w];
    });
    const Shape& rings = w ? shape_ : mine;
    std::size_t first = 0;
    for (std::uint32_t i = 0; i < rings.size(); ++i) {
      const Ring& ring = rings[i];
      int n = 0;
      if (w == 0) n = turns(ring[0]);
      else
        for (const Ring& r : mine)
          for (std::size_t k = 0; k < r.size(); ++k) n += (positive_ ? 1 : -1) * turn(r[k], r[(k + 1) % r.size()], ring[0]);
      const auto step = [&](std::uint32_t c) { return x[c].enters == (w == 0) ? 1 : -1; };
      std::size_t end = first;
      count.clear();
      int low = n, high = n;
      for (; end < order.size() && x[order[end]].ring[w] == i; ++end) {
        count.push_back(n += step(order[end]));
        low = std::min(low, n), high = std::max(high, n);
      }
      // As often as it is inside all the way round, the whole of it belongs to the result.
      const int whole = low > 0 ? low : high < 0 ? high : 0;
      if (whole) add(whole > 0 ? Ring(ring) : Ring(ring.rbegin(), ring.rend()));
      const std::size_t all = end - first;
      if (all) {
        const std::size_t start = static_cast<std::size_t>(std::ranges::find(count, whole) - count.begin()) + 1;
        open.clear();
        for (std::size_t k = 0; k < all; ++k) {
          const std::uint32_t c = order[first + (start + k) % all];
          if (open.empty() || step(open.back()) == step(c)) {
            open.push_back(c);
            continue;
          }
          const std::uint32_t o = open.back();
          open.pop_back();
          if (step(o) > 0) x[o].to = c;
          else x[c].to = o, x[c].backwards = true;
        }
      }
      first = end;
    }
  }
  for (std::uint32_t i = 0; i < x.size(); ++i) {
    if (x[i].used || !x[i].enters) continue;
    Ring r;
    for (std::uint32_t at = i; !x[at].used;) {
      Crossing& in = x[at];
      Crossing& leave = x[in.to];
      in.used = leave.used = true;
      r.push_back(in.p);
      walk(mine[in.ring[0]], in, leave, 0, in.backwards, r);
      r.push_back(leave.p);
      at = leave.to;
      walk(shape_[leave.ring[1]], leave, x[at], 1, leave.backwards, r);
    }
    add(std::move(r));
  }
}

}  // namespace clip
