// Checks the code generator and the C library on OS-9: calls with mixed
// argument sizes, struct return, 32-bit divides, 64-bit and floating point
// arithmetic, varargs, setjmp, static constructors, malloc, files,
// directories and time. Prints one line per failure and a summary.
#define _GNU_SOURCE
#include <errno.h>
#include <os9.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int failures, checks;
#define CHECK(c)                                                               \
  do {                                                                         \
    ++checks;                                                                  \
    if (!(c)) {                                                                \
      ++failures;                                                              \
      printf("FAIL line %d: %s\n", __LINE__, #c);                              \
    }                                                                          \
  } while (0)

// Returns DIR followed by NAME, in a static buffer.
static const char *path(const char *name, const char *dir) {
  static char buf[64];
  snprintf(buf, sizeof buf, "%s%s", dir, name);
  return buf;
}

struct big { long a, b, c; short d; char e; };

// Returns a struct that is too large for registers (the caller gives its
// address).
__attribute__((noinline)) static struct big make_big(long x, short y, char z) {
  struct big b = {x, x * 2, x * 3, y, z};
  return b;
}

// Adds arguments of all the sizes and types.
__attribute__((noinline)) static long mix(char a, short b, long c, long long d,
                                          double e, float f) {
  return a + b + c + (long)(d >> 32) + (long)e + (long)f;
}

// Adds n int arguments that come through varargs.
static long sum(int n, ...) {
  va_list ap;
  long s = 0;
  va_start(ap, n);
  for (int i = 0; i < n; ++i)
    s += va_arg(ap, int);
  va_end(ap);
  return s;
}

static int ctor_ran;
// Sets ctor_ran before main starts.
__attribute__((constructor)) static void ctor(void) { ctor_ran = 42; }

static jmp_buf jb;
// Jumps back to setjmp with the value v.
__attribute__((noinline)) static void jump(int v) { longjmp(jb, v); }

// Splits a count of seconds into hours, minutes and seconds as HHMMSS. On
// the 68020 and later, clang makes 32-bit divides (divs.l and divu.l) with
// the quotient in a register that is not d0. Before clang-retro/llvm PR 86,
// the encoding of these divides also wrote the remainder to d0.
__attribute__((noinline)) static long hms(long t, long h, long m) {
  long hr = t / h, rest = t - hr * h, mn = rest / m;
  return hr * 10000 + mn * 100 + (rest - mn * m);
}

// The unsigned version of hms.
__attribute__((noinline)) static unsigned long uhms(unsigned long t,
                                                    unsigned long h,
                                                    unsigned long m) {
  unsigned long hr = t / h, rest = t - hr * h, mn = rest / m;
  return hr * 10000 + mn * 100 + (rest - mn * m);
}

volatile long vsec = 4000, vhour = 3600, vmin = 60;
volatile long long v64 = 0x123456789abcdefLL;
volatile double vd = 2.5;
long data_word = 0x12345678;
char bss_buf[1000];

// Receives signals (os9_intercept).
static void on_signal(int sig) { (void)sig; }

// Does the checks and prints the summary. Returns 1 if a check fails.
int main(void) {
  // Code generation.
  struct big b = make_big(1000, -5, 'x');
  CHECK(b.a == 1000 && b.b == 2000 && b.c == 3000 && b.d == -5 && b.e == 'x');
  CHECK(mix(1, 2, 3, 4LL << 32, 5.9, 6.5f) == 21);
  CHECK(sum(4, 10, 20, 30, 40) == 100);
  CHECK(v64 / 1000 == 81985529216486LL && v64 % 1000 == 895);
  CHECK((unsigned long long)v64 >> 40 == 0x12345);
  CHECK(hms(vsec, vhour, vmin) == 10640);
  CHECK(uhms(vsec, vhour, vmin) == 10640);
  CHECK((vsec % vhour) / vmin == 6);
  double dv = vd;
  CHECK(dv * 4 == 10.0 && (int)(dv * dv * 100) == 625);
  char fbuf[32];
  snprintf(fbuf, sizeof fbuf, "%.3f %g %e", 3.14159, 0.5, 12345.0);
  CHECK(!strcmp(fbuf, "3.142 0.5 1.234500e+04"));
  CHECK(ctor_ran == 42);
  CHECK(data_word == 0x12345678);
  int zero = 1;
  for (unsigned i = 0; i < sizeof bss_buf; ++i)
    zero &= bss_buf[i] == 0;
  CHECK(zero);
  int j = setjmp(jb);
  if (!j)
    jump(7);
  CHECK(j == 7);

  // malloc.
  char *p = malloc(100000);
  CHECK(p != NULL);
  if (p) {
    memset(p, 0x5a, 100000);
    p = realloc(p, 200000);
    CHECK(p && p[99999] == 0x5a);
    free(p);
  }

  // Files. On a CD-i player the current directory is the disc, which is
  // read-only: use the NVRAM device /nvr there. It has no directories.
  const char *dir = "";
  FILE *f = fopen("abitest.txt", "w");
  if (!f) {
    dir = "/nvr/";
    f = fopen(path("abitest.txt", dir), "w");
  }
  CHECK(f != NULL);
  if (f) {
    fprintf(f, "line %d\nsecond line\n", 1);
    fclose(f);
  }
  f = fopen(path("abitest.txt", dir), "a");
  CHECK(f != NULL);
  if (f) {
    fputs("third\n", f);
    fclose(f);
  }
  struct stat st;
  CHECK(stat(path("abitest.txt", dir), &st) == 0 && st.st_size == 25 &&
        S_ISREG(st.st_mode));
  f = fopen(path("abitest.txt", dir), "r");
  char line[64] = "";
  CHECK(f && fgets(line, sizeof line, f) && !strcmp(line, "line 1\n"));
  CHECK(f && fgets(line, sizeof line, f) && !strcmp(line, "second line\n"));
  CHECK(f && fgets(line, sizeof line, f) && !strcmp(line, "third\n"));
  CHECK(f && !fgets(line, sizeof line, f) && feof(f));
  if (f) {
    unsigned long size = 0;
    CHECK(os9_gs_size(fileno(f), &size) == 0 && size == 25);
    fseek(f, 5, SEEK_SET);
    CHECK(fgetc(f) == '1' && ftell(f) == 6);
    fclose(f);
  }
  CHECK(fopen("nosuch.txt", "r") == NULL && errno == ENOENT);
  if (!*dir) {
  CHECK(mkdir("abidir", 0777) == 0);
  CHECK(stat("abidir", &st) == 0 && S_ISDIR(st.st_mode));
  CHECK(chdir("abidir") == 0);
  f = fopen("inner.txt", "w");
  CHECK(f != NULL);
  if (f)
    fclose(f);
  CHECK(access("inner.txt", R_OK) == 0);
  CHECK(remove("inner.txt") == 0);
  CHECK(chdir("..") == 0);
  CHECK(rmdir("abidir") == 0);
  CHECK(stat("abidir", &st) == -1 && errno == ENOENT);
  }
  CHECK(remove(path("abitest.txt", dir)) == 0);

  // Time.
  time_t t = time(NULL);
  CHECK(t > 315532800); // after 1980
  struct timespec a, c;
  clock_gettime(CLOCK_MONOTONIC, &a);
  struct timespec d = {0, 100000000};
  nanosleep(&d, NULL);
  clock_gettime(CLOCK_MONOTONIC, &c);
  long ms = (c.tv_sec - a.tv_sec) * 1000 + (c.tv_nsec - a.tv_nsec) / 1000000;
  CHECK(ms >= 95 && ms < 1000);

  // OS-9 calls through libcdi: a signal intercept routine.
  CHECK(os9_intercept(on_signal) == 0);
  CHECK(os9_intercept(NULL) == 0);

  // isatty: the console is a terminal.
  CHECK(isatty(1) && isatty(2));

  fprintf(stderr, "stderr works\n");
  printf("abitest: %d checks, %d failures\n", checks, failures);
  return failures != 0;
}
