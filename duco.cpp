#include "duco.h"

#include <stdio.h>
#include <string.h>

// SHA-1: BearSSL in the ESP8266 core on the board, OpenSSL on a PC.
// Both are used the same way: copy the context, add bytes, read the digest from the copy.
#ifdef ESP8266
#include <bearssl/bearssl.h>
typedef br_sha1_context Sha1;
static void sha1Init(Sha1* c) { br_sha1_init(c); }
static void sha1Add(Sha1* c, const void* d, size_t n) { br_sha1_update(c, d, n); }
static void sha1Out(Sha1* c, uint8_t* out) { br_sha1_out(c, out); }
#else
#define OPENSSL_SUPPRESS_DEPRECATED
#include <openssl/sha.h>
typedef SHA_CTX Sha1;
static void sha1Init(Sha1* c) { SHA1_Init(c); }
static void sha1Add(Sha1* c, const void* d, size_t n) { SHA1_Update(c, d, n); }
static void sha1Out(Sha1* c, uint8_t* out) { SHA1_Final(out, c); }
#endif

// Largest diff for which 100*diff+1 still fits in uint32_t.
static const uint32_t MAX_DIFF = (UINT32_MAX - 1) / 100;

static int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static bool isHex40(const char* s) {
  for (int i = 0; i < 40; i++)
    if (hexValue(s[i]) < 0) return false;
  return s[40] == ',';
}

bool duco_parse_job(const char* line, DucoJob* job) {
  // lastHash(40) , expectedHash(40) , diff [\r | ,more]
  if (strlen(line) < 83 || !isHex40(line) || !isHex40(line + 41)) return false;
  const char* p = line + 82;
  uint32_t diff = 0;
  if (*p < '0' || *p > '9') return false;
  for (; *p >= '0' && *p <= '9'; p++) {
    diff = diff * 10 + (*p - '0');
    if (diff > MAX_DIFF) return false;
  }
  if (diff == 0 || (*p != '\0' && *p != '\r' && *p != ',')) return false;

  memcpy(job->lastHash, line, 40);
  job->lastHash[40] = '\0';
  for (int i = 0; i < 20; i++)
    job->expected[i] = (uint8_t)(hexValue(line[41 + 2 * i]) << 4 | hexValue(line[42 + 2 * i]));
  job->diff = diff;
  return true;
}

DucoResult duco_search(const DucoJob& job, void (*idle)()) {
  Sha1 prefix;
  sha1Init(&prefix);
  sha1Add(&prefix, job.lastHash, 40);

  const uint32_t last = 100 * job.diff;
  char digits[10];
  uint8_t digest[20];
  for (uint32_t nonce = 0;; nonce++) {
    int len = 0;  // decimal digits of nonce, written from the end of the buffer
    uint32_t n = nonce;
    do {
      digits[sizeof digits - 1 - len++] = (char)('0' + n % 10);
      n /= 10;
    } while (n);

    Sha1 ctx = prefix;
    sha1Add(&ctx, digits + sizeof digits - len, len);
    sha1Out(&ctx, digest);
    if (memcmp(digest, job.expected, 20) == 0) return {true, nonce, nonce + 1};
    if (nonce == last) return {false, 0, last + 1};
    if (idle && (nonce & 1023) == 1023) idle();
  }
}

DucoFeedback duco_feedback(const char* line) {
  if (line[0] == '\0') return DUCO_TIMEOUT;
  if (strcmp(line, "GOOD") == 0 || strcmp(line, "BLOCK") == 0) return DUCO_ACCEPTED;
  return DUCO_REJECTED;
}

// Points just past `"key"` and the colon, or null.
static const char* jsonValue(const char* json, const char* key) {
  const char* p = strstr(json, key);
  if (!p) return nullptr;
  p += strlen(key);
  while (*p == ' ') p++;
  if (*p++ != ':') return nullptr;
  while (*p == ' ') p++;
  return p;
}

bool duco_parse_pool(const char* json, char* host, size_t hostSize, uint16_t* port) {
  const char* ip = jsonValue(json, "\"ip\"");
  const char* pt = jsonValue(json, "\"port\"");
  if (!ip || !pt || *ip != '"') return false;
  ip++;
  const char* end = strchr(ip, '"');
  if (!end || end == ip || (size_t)(end - ip) >= hostSize) return false;

  uint32_t value = 0;
  if (*pt < '0' || *pt > '9') return false;
  for (; *pt >= '0' && *pt <= '9'; pt++) {
    value = value * 10 + (*pt - '0');
    if (value > 65535) return false;
  }
  if (value == 0) return false;

  memcpy(host, ip, end - ip);
  host[end - ip] = '\0';
  *port = (uint16_t)value;
  return true;
}

void duco_job_request(char* buf, size_t size, const char* user, const char* miningKey) {
  // "ESP8266H" is the difficulty tier the official ESP8266 miner asks for.
  snprintf(buf, size, "JOB,%s,ESP8266H,%s\n", user, miningKey);
}

void duco_result_line(char* buf, size_t size, uint32_t nonce, uint32_t hashrate,
                      const char* rig, const char* chipId, unsigned walletId) {
  snprintf(buf, size, "%lu,%lu," DUCO_SOFTWARE ",%s,DUCOID%s,%u\n", (unsigned long)nonce,
           (unsigned long)hashrate, rig, chipId, walletId);
}
