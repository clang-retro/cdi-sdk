// Checks the C++ library on OS-9 without exceptions: containers, strings,
// algorithms, iostreams, static constructors and virtual calls. Prints one
// line per failure and a summary.
#include <algorithm>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

static int failures, checks;
#define CHECK(c)                                                               \
  do {                                                                         \
    ++checks;                                                                  \
    if (!(c)) {                                                                \
      ++failures;                                                              \
      std::printf("FAIL line %d: %s\n", __LINE__, #c);                         \
    }                                                                          \
  } while (0)

struct Shape {
  virtual ~Shape() = default;
  /// Returns the area of the shape.
  virtual int area() const = 0;
};

struct Rect : Shape {
  int w, h;
  /// Makes a W by H rectangle.
  Rect(int w, int h) : w(w), h(h) {}
  /// Returns the area of the rectangle.
  int area() const override { return w * h; }
};

struct Square : Rect {
  /// Makes an S by S square.
  explicit Square(int s) : Rect(s, s) {}
};

static int ctor_ran;
struct Init {
  /// Records that the static constructors ran.
  Init() { ctor_ran = 42; }
} init;

/// Runs the checks and returns the number of failures.
int main() {
  CHECK(ctor_ran == 42);

  std::vector<int> v{5, 3, 9, 1, 7};
  std::sort(v.begin(), v.end());
  CHECK(v.front() == 1 && v.back() == 9);

  std::map<std::string, int> m;
  m["one"] = 1;
  m["two"] = 2;
  m["three"] = 3;
  CHECK(m.size() == 3 && m["two"] == 2);

  std::string s = "Hello";
  s += ", C++";
  CHECK(s == "Hello, C++" && s.find("C++") == 7);

  std::vector<std::unique_ptr<Shape>> shapes;
  shapes.push_back(std::make_unique<Rect>(2, 3));
  shapes.push_back(std::make_unique<Square>(4));
  int total = 0;
  for (auto &p : shapes)
    total += p->area();
  CHECK(total == 22);

  std::ostringstream os;
  os << "pi=" << 3.25 << " n=" << 12345 << ' ' << std::hex << 255;
  CHECK(os.str() == "pi=3.25 n=12345 ff");
  std::istringstream is("10 20 30");
  int a = 0, b = 0, c = 0;
  is >> a >> b >> c;
  CHECK(a + b + c == 60);

  std::cout << "iostream works: " << s << std::endl;
  std::printf("cxxtest: %d checks, %d failures\n", checks, failures);
  return failures != 0;
}
