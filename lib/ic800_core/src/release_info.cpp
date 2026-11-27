#include "release_info.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace ic800 {

namespace {

class Json {
 public:
  Json(const char* s, size_t n) : p_(s), end_(s + n) {}

  bool ok() const { return ok_; }
  void fail() { ok_ = false; }

  void ws() {
    while (p_ < end_ && (*p_ == ' ' || *p_ == '\t' || *p_ == '\n' || *p_ == '\r')) ++p_;
  }

  bool peek(char c) {
    ws();
    return p_ < end_ && *p_ == c;
  }

  bool eat(char c) {
    if (!peek(c)) return false;
    ++p_;
    return true;
  }

  // Chaîne JSON vers dst (tronquée à cap - 1). ascii_only : caractères non
  // ASCII remplacés par « ? ». dst peut être nul (chaîne ignorée).
  bool string(char* dst, size_t cap, bool ascii_only) {
    if (!eat('"')) return fail(), false;
    size_t n = 0;
    auto put = [&](char c) {
      if (dst && n + 1 < cap) dst[n++] = c;
    };
    while (p_ < end_ && *p_ != '"') {
      char c = *p_++;
      if (c == '\\') {
        if (p_ >= end_) return fail(), false;
        const char e = *p_++;
        switch (e) {
          case '"': case '\\': case '/': put(e); break;
          case 'b': put('\b'); break;
          case 'f': put('\f'); break;
          case 'n': put('\n'); break;
          case 'r': put('\r'); break;
          case 't': put('\t'); break;
          case 'u': {
            if (end_ - p_ < 4) return fail(), false;
            unsigned v = 0;
            for (int i = 0; i < 4; ++i) {
              const char h = *p_++;
              if (!std::isxdigit(static_cast<unsigned char>(h))) return fail(), false;
              v = v * 16 + static_cast<unsigned>(std::isdigit(static_cast<unsigned char>(h)) ? h - '0' : (std::tolower(h) - 'a' + 10));
            }
            put(v < 0x80 ? static_cast<char>(v) : '?');
            break;
          }
          default:
            return fail(), false;
        }
      } else if (ascii_only && (static_cast<unsigned char>(c) & 0x80)) {
        // Octet de tête UTF-8 : un « ? » par caractère, octets de suite ignorés.
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) put('?');
      } else {
        put(c);
      }
    }
    if (p_ >= end_) return fail(), false;
    ++p_;  // guillemet fermant
    if (dst && cap) dst[n] = 0;
    return true;
  }

  bool number(double* out) {
    ws();
    const char* s = p_;
    while (p_ < end_ && (std::isdigit(static_cast<unsigned char>(*p_)) || *p_ == '-' || *p_ == '+' ||
                         *p_ == '.' || *p_ == 'e' || *p_ == 'E')) {
      ++p_;
    }
    if (p_ == s) return fail(), false;
    double v = 0, frac = 0.1;
    bool neg = false, dot = false;
    for (const char* q = s; q < p_ && *q != 'e' && *q != 'E'; ++q) {
      if (*q == '-') {
        neg = true;
      } else if (*q == '.') {
        dot = true;
      } else if (*q >= '0' && *q <= '9') {
        if (dot) {
          v += (*q - '0') * frac;
          frac /= 10;
        } else {
          v = v * 10 + (*q - '0');
        }
      }
    }
    if (out) *out = neg ? -v : v;
    return true;
  }

  bool literal(const char* word) {
    ws();
    const size_t n = std::strlen(word);
    if (static_cast<size_t>(end_ - p_) < n || std::strncmp(p_, word, n) != 0) return fail(), false;
    p_ += n;
    return true;
  }

  bool skip(int depth = 0) {
    if (depth > 32) return fail(), false;
    ws();
    if (p_ >= end_) return fail(), false;
    switch (*p_) {
      case '"':
        return string(nullptr, 0, false);
      case '{':
        ++p_;
        if (eat('}')) return true;
        do {
          if (!string(nullptr, 0, false) || !eat(':') || !skip(depth + 1)) return fail(), false;
        } while (eat(','));
        return eat('}') || (fail(), false);
      case '[':
        ++p_;
        if (eat(']')) return true;
        do {
          if (!skip(depth + 1)) return false;
        } while (eat(','));
        return eat(']') || (fail(), false);
      case 't':
        return literal("true");
      case 'f':
        return literal("false");
      case 'n':
        return literal("null");
      default:
        return number(nullptr);
    }
  }

 private:
  const char* p_;
  const char* end_;
  bool ok_ = true;
};

struct Asset {
  char name[96] = {};
  char url[384] = {};
  char digest[80] = {};
  double size = 0;
};

bool parseAsset(Json& j, Asset* a) {
  if (!j.eat('{')) return j.fail(), false;
  if (j.eat('}')) return true;
  do {
    char key[32];
    if (!j.string(key, sizeof key, false) || !j.eat(':')) return false;
    if (std::strcmp(key, "name") == 0 && j.peek('"')) {
      if (!j.string(a->name, sizeof a->name, false)) return false;
    } else if (std::strcmp(key, "browser_download_url") == 0 && j.peek('"')) {
      if (!j.string(a->url, sizeof a->url, false)) return false;
    } else if (std::strcmp(key, "digest") == 0 && j.peek('"')) {
      if (!j.string(a->digest, sizeof a->digest, false)) return false;
    } else if (std::strcmp(key, "size") == 0 && !j.peek('"')) {
      if (!j.number(&a->size)) return false;
    } else if (!j.skip()) {
      return false;
    }
  } while (j.eat(','));
  return j.eat('}') || (j.fail(), false);
}

bool isHex64(const char* s) {
  for (int i = 0; i < 64; ++i) {
    if (!std::isxdigit(static_cast<unsigned char>(s[i]))) return false;
  }
  return true;
}

void lowerHex(const char* src, char out[65]) {
  for (int i = 0; i < 64; ++i) out[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(src[i])));
  out[64] = 0;
}

}  // namespace

bool parseLatestRelease(const char* json, size_t len, const char* asset_name, ReleaseInfo* out) {
  *out = ReleaseInfo();
  if (json == nullptr) return false;
  Json j(json, len);
  if (!j.eat('{')) return false;
  char sha_name[112];
  std::snprintf(sha_name, sizeof sha_name, "%.96s.sha256", asset_name);
  if (!j.eat('}')) {
    do {
      char key[32];
      if (!j.string(key, sizeof key, false) || !j.eat(':')) return false;
      if (std::strcmp(key, "tag_name") == 0 && j.peek('"')) {
        if (!j.string(out->tag, sizeof out->tag, false)) return false;
      } else if (std::strcmp(key, "body") == 0 && j.peek('"')) {
        if (!j.string(out->notes, sizeof out->notes, true)) return false;
      } else if (std::strcmp(key, "assets") == 0 && j.peek('[')) {
        j.eat('[');
        if (!j.eat(']')) {
          do {
            Asset a;
            if (!parseAsset(j, &a)) return false;
            if (std::strcmp(a.name, asset_name) == 0) {
              out->has_asset = true;
              std::snprintf(out->asset_url, sizeof out->asset_url, "%s", a.url);
              out->asset_size = a.size > 0 ? static_cast<uint32_t>(a.size) : 0;
              if (std::strncmp(a.digest, "sha256:", 7) == 0 && std::strlen(a.digest) >= 71 &&
                  isHex64(a.digest + 7)) {
                lowerHex(a.digest + 7, out->asset_sha256);
              }
            } else if (std::strcmp(a.name, sha_name) == 0) {
              std::snprintf(out->sha_url, sizeof out->sha_url, "%s", a.url);
            }
          } while (j.eat(','));
          if (!j.eat(']')) return false;
        }
      } else if (!j.skip()) {
        return false;
      }
    } while (j.eat(','));
    if (!j.eat('}')) return false;
  }
  return j.ok() && out->tag[0] != 0;
}

bool parseSha256File(const char* text, size_t len, char out[65]) {
  size_t i = 0;
  while (i < len && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
  if (len - i < 64 || !isHex64(text + i)) return false;
  if (len - i > 64 && std::isxdigit(static_cast<unsigned char>(text[i + 64]))) return false;
  lowerHex(text + i, out);
  return true;
}

}  // namespace ic800
