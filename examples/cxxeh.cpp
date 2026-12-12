// Checks C++ exceptions and RTTI on OS-9: a throw through frames with
// destructors, library exceptions, rethrow, catch by type, dynamic_cast
// and typeid. Build it with -fexceptions -frtti. Prints one line per
// failure and a summary.
#include <cstdio>
#include <new>
#include <stdexcept>
#include <string>
#include <typeinfo>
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

struct Guard {
  int *n;
  /// Counts the destructors that ran.
  ~Guard() { ++*n; }
};

struct Base {
  virtual ~Base() = default;
};
struct Derived : Base {
  int v = 7;
};

struct MyError : std::runtime_error {
  int code;
  /// Makes an error with the code C.
  explicit MyError(int c) : std::runtime_error("mine"), code(c) {}
};

/// Calls itself N times, each with a Guard, then throws MyError(99).
__attribute__((noinline)) static void deep(int n, int *dtors) {
  Guard g{dtors};
  if (n == 0)
    throw MyError(99);
  deep(n - 1, dtors);
}

/// Runs the checks and returns the number of failures.
int main() {
  int dtors = 0;
  try {
    deep(5, &dtors);
  } catch (const MyError &e) {
    CHECK(e.code == 99 && dtors == 6);
  }

  try {
    std::vector<int> v(3);
    (void)v.at(10);
    CHECK(false);
  } catch (const std::out_of_range &) {
    CHECK(true);
  }

  try {
    try {
      throw 5;
    } catch (int) {
      throw;
    }
  } catch (int x) {
    CHECK(x == 5);
  }

  try {
    throw std::string("text");
  } catch (const std::string &s) {
    CHECK(s == "text");
  }

  try {
    throw 1.5;
  } catch (int) {
    CHECK(false);
  } catch (double d) {
    CHECK(d == 1.5);
  }

  Base *b = new Derived;
  CHECK(dynamic_cast<Derived *>(b) && dynamic_cast<Derived *>(b)->v == 7);
  CHECK(typeid(*b) == typeid(Derived));
  delete b;

  try {
    throw std::bad_alloc();
  } catch (const std::exception &e) {
    CHECK(std::string(e.what()).size() > 0);
  }

  std::printf("cxxeh: %d checks, %d failures\n", checks, failures);
  return failures != 0;
}
