// Prints a greeting with the C library, and the arguments of the program.
#include <stdio.h>

// Prints the greeting and one line for each argument.
int main(int argc, char **argv) {
  printf("Hello from clang on OS-9 (%s)!\n", argv[0]);
  for (int i = 1; i < argc; ++i)
    printf("arg %d: %s\n", i, argv[i]);
  return 0;
}
