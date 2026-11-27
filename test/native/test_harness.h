// Mini-framework de tests, sans dépendance, compilable avec MSVC et g++.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace th {

struct Case {
  const char* name;
  void (*fn)();
};

inline std::vector<Case>& registry() {
  static std::vector<Case> cases;
  return cases;
}

inline int& failures() {
  static int n = 0;
  return n;
}

struct Registrar {
  Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

inline void fail(const char* file, int line, const char* what) {
  std::printf("    ECHEC %s:%d : %s\n", file, line, what);
  ++failures();
}

}  // namespace th

#define TEST(name)                                     \
  static void name();                                  \
  static th::Registrar th_reg_##name(#name, &name);    \
  static void name()

#define CHECK(cond)                                    \
  do {                                                 \
    if (!(cond)) th::fail(__FILE__, __LINE__, #cond);  \
  } while (0)

#define CHECK_EQ(a, b)                                                       \
  do {                                                                       \
    long long th_a = static_cast<long long>(a);                              \
    long long th_b = static_cast<long long>(b);                              \
    if (th_a != th_b) {                                                      \
      char th_msg[256];                                                      \
      std::snprintf(th_msg, sizeof th_msg, "%s == %s (%lld != %lld)", #a, #b, \
                    th_a, th_b);                                             \
      th::fail(__FILE__, __LINE__, th_msg);                                  \
    }                                                                        \
  } while (0)

#define CHECK_NEAR(a, b, tol)                                                     \
  do {                                                                            \
    double th_a = static_cast<double>(a);                                         \
    double th_b = static_cast<double>(b);                                         \
    if (!(std::fabs(th_a - th_b) <= (tol))) {                                     \
      char th_msg[256];                                                           \
      std::snprintf(th_msg, sizeof th_msg, "%s ~= %s (%.6f vs %.6f, tol %.6f)", #a, \
                    #b, th_a, th_b, static_cast<double>(tol));                    \
      th::fail(__FILE__, __LINE__, th_msg);                                       \
    }                                                                             \
  } while (0)

// Compare un tampon encodé à des octets attendus.
#define CHECK_BYTES(buf, len, ...)                                              \
  do {                                                                          \
    const uint8_t th_exp[] = {__VA_ARGS__};                                     \
    size_t th_len = static_cast<size_t>(len);                                   \
    if (th_len != sizeof th_exp) {                                              \
      char th_msg[128];                                                         \
      std::snprintf(th_msg, sizeof th_msg, "taille %zu au lieu de %zu", th_len,  \
                    sizeof th_exp);                                             \
      th::fail(__FILE__, __LINE__, th_msg);                                     \
    } else {                                                                    \
      for (size_t th_i = 0; th_i < th_len; ++th_i) {                            \
        if ((buf)[th_i] != th_exp[th_i]) {                                      \
          char th_msg[128];                                                     \
          std::snprintf(th_msg, sizeof th_msg, "octet %zu : 0x%02X au lieu de 0x%02X", \
                        th_i, (buf)[th_i], th_exp[th_i]);                       \
          th::fail(__FILE__, __LINE__, th_msg);                                 \
          break;                                                                \
        }                                                                       \
      }                                                                         \
    }                                                                           \
  } while (0)
