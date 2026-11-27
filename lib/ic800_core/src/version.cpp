#include "version.h"

#include <cstdlib>
#include <cstring>

namespace ic800 {

namespace {

bool parseNumber(const char*& p, unsigned* out) {
  if (*p < '0' || *p > '9') return false;
  unsigned long v = 0;
  while (*p >= '0' && *p <= '9') {
    v = v * 10 + static_cast<unsigned>(*p - '0');
    if (v > 1000000UL) return false;
    ++p;
  }
  *out = static_cast<unsigned>(v);
  return true;
}

bool isNumeric(const char* s, size_t n) {
  if (n == 0) return false;
  for (size_t i = 0; i < n; ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
  }
  return true;
}

// Compare deux listes d'identifiants séparés par des points (SemVer §11).
int comparePre(const char* a, const char* b) {
  while (*a && *b) {
    const char* ea = std::strchr(a, '.');
    const char* eb = std::strchr(b, '.');
    const size_t na = ea ? static_cast<size_t>(ea - a) : std::strlen(a);
    const size_t nb = eb ? static_cast<size_t>(eb - b) : std::strlen(b);
    const bool num_a = isNumeric(a, na), num_b = isNumeric(b, nb);
    int c;
    if (num_a && num_b) {
      const unsigned long va = std::strtoul(a, nullptr, 10), vb = std::strtoul(b, nullptr, 10);
      c = va < vb ? -1 : (va > vb ? 1 : 0);
    } else if (num_a != num_b) {
      c = num_a ? -1 : 1;  // numérique < alphanumérique
    } else {
      const int m = std::strncmp(a, b, na < nb ? na : nb);
      c = m != 0 ? m : (na < nb ? -1 : (na > nb ? 1 : 0));
    }
    if (c != 0) return c < 0 ? -1 : 1;
    a += na + (ea ? 1 : 0);
    b += nb + (eb ? 1 : 0);
  }
  if (*a) return 1;   // plus d'identifiants = plus récent
  if (*b) return -1;
  return 0;
}

}  // namespace

bool parseVersion(const char* text, Version* out) {
  if (text == nullptr || out == nullptr) return false;
  Version v;
  const char* p = text;
  while (*p == ' ') ++p;
  if (*p == 'v' || *p == 'V') ++p;
  if (!parseNumber(p, &v.major) || *p != '.') return false;
  ++p;
  if (!parseNumber(p, &v.minor)) return false;
  if (*p == '.') {
    ++p;
    if (!parseNumber(p, &v.patch)) return false;
  }
  if (*p == '-') {
    ++p;
    size_t n = 0;
    while (p[n] && p[n] != '+' && p[n] != ' ') ++n;
    if (n == 0 || n >= sizeof v.pre) return false;
    std::memcpy(v.pre, p, n);
    v.pre[n] = 0;
    p += n;
  }
  if (*p == '+') {
    while (*p && *p != ' ') ++p;  // métadonnées ignorées
  }
  while (*p == ' ') ++p;
  if (*p != 0) return false;
  *out = v;
  return true;
}

int compareVersions(const Version& a, const Version& b) {
  if (a.major != b.major) return a.major < b.major ? -1 : 1;
  if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
  if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
  const bool pa = a.pre[0] != 0, pb = b.pre[0] != 0;
  if (pa != pb) return pa ? -1 : 1;  // pré-version < version finale
  return pa ? comparePre(a.pre, b.pre) : 0;
}

bool isNewerVersion(const char* candidate, const char* current) {
  Version c, cur;
  if (!parseVersion(candidate, &c)) return false;
  if (!parseVersion(current, &cur)) return true;  // version locale illisible : on propose
  return compareVersions(c, cur) > 0;
}

}  // namespace ic800
