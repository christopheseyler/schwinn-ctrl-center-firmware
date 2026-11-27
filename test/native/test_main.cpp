#include "test_harness.h"

int main() {
  int run = 0;
  for (const th::Case& c : th::registry()) {
    int before = th::failures();
    c.fn();
    ++run;
    std::printf("%s %s\n", th::failures() == before ? "[ ok ]" : "[ECHEC]", c.name);
  }
  std::printf("\n%d tests, %d echec(s)\n", run, th::failures());
  return th::failures() == 0 ? 0 : 1;
}
