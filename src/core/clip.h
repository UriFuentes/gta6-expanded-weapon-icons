#pragma once
#include <cstdint>
#include <vector>

// Cutting outlines to the inside of others.
namespace clip {

struct Point {
  double x, y;
};
using Ring = std::vector<Point>;  // closed, without the first point again at the end
// Outlines that do not cross each other, holes running the other way.
using Shape = std::vector<Ring>;

struct Box {
  double x0, y0, x1, y1;
};

class Region {
 public:
  explicit Region(Shape shape);
  // Adds to `out` what of `s`, moved by (dx, dy), lies in the region, running the same ways as the
  // region. No corner of one may lie on an edge of the other.
  void cut(const Shape& s, double dx, double dy, Shape& out) const;
  Box box() const { return box_; }

 private:
  int turns(Point p) const;  // how often it goes round p
  int row(double y) const;

  Shape shape_;
  Box box_{};
  bool positive_ = true;  // which way its outer outlines run
  struct Edge {
    std::uint32_t ring, at;
  };
  double rowHeight_ = 1;
  std::vector<std::vector<Edge>> rows_;  // the edges that touch each strip of the box
};

}  // namespace clip
