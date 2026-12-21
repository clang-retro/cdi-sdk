// Checks the C++ library on OS-9 without exceptions: containers, strings,
// algorithms, iostreams, static constructors and virtual calls. Prints one
// line per failure and a summary.
#include <algorithm>
#include <atomic>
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

struct Triple {
  int a, b, c;
};

/// Checks std::atomic on types that need the libcdi atomic library calls
/// on the 68000: 1- and 2-byte read-modify-write operations, atomic_flag,
/// and an object that is larger than 4 bytes.
static void check_atomics() {
  std::atomic<char> ch{1};
  CHECK(ch.fetch_or(2) == 1 && ch.load() == 3);
  CHECK(ch.exchange(9) == 3 && ch.load() == 9);
  std::atomic<short> sh{6};
  CHECK(sh.fetch_xor(3) == 6 && sh.load() == 5);
  CHECK(sh.fetch_add(10) == 5 && sh.load() == 15);
  short e = 15;
  CHECK(sh.compare_exchange_strong(e, 1) && sh.load() == 1);
  CHECK(!sh.compare_exchange_strong(e, 2) && e == 1);
  std::atomic_flag f;
  CHECK(!f.test_and_set() && f.test_and_set());
  f.clear();
  CHECK(!f.test());
  std::atomic<Triple> t{Triple{1, 2, 3}};
  Triple old = t.exchange(Triple{4, 5, 6});
  CHECK(old.a == 1 && old.c == 3 && t.load().b == 5);
  Triple want{4, 5, 6};
  CHECK(t.compare_exchange_strong(want, Triple{7, 8, 9}) && t.load().c == 9);
  CHECK(!t.compare_exchange_strong(want, Triple{}) && want.a == 7);
  t.store(Triple{0, 0, 1});
  CHECK(t.load().c == 1);
}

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

  check_atomics();

  std::cout << "iostream works: " << s << std::endl;
  std::printf("cxxtest: %d checks, %d failures\n", checks, failures);
  return failures != 0;
}
