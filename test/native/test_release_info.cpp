#include <cstring>

#include "release_info.h"
#include "test_harness.h"

using namespace ic800;

namespace {

// Extrait réaliste de la réponse GitHub (objets imbriqués, échappements, UTF-8).
const char* kRelease = R"({
  "url": "https://api.github.com/repos/o/r/releases/1",
  "id": 123456, "draft": false, "prerelease": false,
  "author": {"login": "o", "id": 1, "site_admin": false},
  "tag_name": "v0.2.0",
  "name": "v0.2.0",
  "body": "- New \"Training\" programs\n- Fixed a crash — thanks\n- Café été Ã©",
  "assets": [
    {"url": "x", "id": 9, "name": "firmware-factory.bin", "uploader": {"login": "o", "tags": [1, 2]},
     "size": 2000000, "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/firmware-factory.bin"},
    {"url": "y", "id": 10, "name": "firmware.bin", "label": null, "size": 1572864,
     "digest": "sha256:ABCDEF0123456789abcdef0123456789ABCDEF0123456789abcdef0123456789",
     "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/firmware.bin"},
    {"name": "firmware.bin.sha256", "size": 79,
     "browser_download_url": "https://github.com/o/r/releases/download/v0.2.0/firmware.bin.sha256"}
  ],
  "reactions": {"+1": 3, "total_count": 3}
})";

}  // namespace

TEST(release_lecture_github) {
  ReleaseInfo r;
  CHECK(parseLatestRelease(kRelease, std::strlen(kRelease), "firmware.bin", &r));
  CHECK(std::strcmp(r.tag, "v0.2.0") == 0);
  CHECK(r.has_asset);
  CHECK(std::strcmp(r.asset_url, "https://github.com/o/r/releases/download/v0.2.0/firmware.bin") == 0);
  CHECK_EQ(r.asset_size, 1572864);
  CHECK(std::strcmp(r.asset_sha256, "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789") == 0);
  CHECK(std::strstr(r.sha_url, "firmware.bin.sha256") != nullptr);
  CHECK(std::strncmp(r.notes, "- New \"Training\" programs\n- Fixed a crash ? thanks", 49) == 0);
  CHECK(std::strstr(r.notes, "Caf? ?t? ?") != nullptr);  // non ASCII remplacé
}

TEST(release_sans_asset_ni_digest) {
  const char* j = R"({"tag_name":"v1.0.0","assets":[{"name":"other.bin","size":1}],"body":null})";
  ReleaseInfo r;
  CHECK(parseLatestRelease(j, std::strlen(j), "firmware.bin", &r));
  CHECK(!r.has_asset);
  CHECK(r.asset_sha256[0] == 0);
  CHECK(r.notes[0] == 0);
}

TEST(release_json_invalide) {
  ReleaseInfo r;
  const char* bad1 = R"({"tag_name":"v1.0.0","assets":[{"name":"firmware.bin")";
  CHECK(!parseLatestRelease(bad1, std::strlen(bad1), "firmware.bin", &r));
  const char* bad2 = R"({"message":"Not Found"})";
  CHECK(!parseLatestRelease(bad2, std::strlen(bad2), "firmware.bin", &r));  // pas de tag
  CHECK(!parseLatestRelease("", 0, "firmware.bin", &r));
}

TEST(release_fichier_sha256) {
  char h[65];
  const char* t = "ABCDEF0123456789abcdef0123456789ABCDEF0123456789abcdef0123456789  firmware.bin\n";
  CHECK(parseSha256File(t, std::strlen(t), h));
  CHECK(std::strcmp(h, "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789") == 0);
  CHECK(!parseSha256File("1234", 4, h));
  const char* long_hex = "abcdef0123456789abcdef0123456789abcdef0123456789abcdef01234567890";
  CHECK(!parseSha256File(long_hex, std::strlen(long_hex), h));
}
