// Host test for duco.cpp. Run: ./test.sh
#include "../DUCO_miner/duco.h"

#include <openssl/sha.h>
#include <stdio.h>
#include <string.h>
#include <string>

static int failures = 0;
#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
      failures++;                                                     \
    }                                                                 \
  } while (0)

static const char* LAST = "0123456789abcdef0123456789abcdef01234567";

// The job line a pool sends when the answer is `nonce`.
static std::string jobLine(const char* last, uint32_t nonce, uint32_t diff) {
  std::string in = std::string(last) + std::to_string(nonce);
  unsigned char d[20];
  SHA1((const unsigned char*)in.data(), in.size(), d);
  char hex[41];
  for (int i = 0; i < 20; i++) snprintf(hex + 2 * i, 3, "%02x", d[i]);
  return std::string(last) + "," + hex + "," + std::to_string(diff);
}

static int idleCalls = 0;
static void countIdle() { idleCalls++; }

static void testParseJob() {
  DucoJob job;
  std::string line = jobLine(LAST, 5, 10);
  CHECK(duco_parse_job(line.c_str(), &job));
  CHECK(strcmp(job.lastHash, LAST) == 0);
  CHECK(job.diff == 10);
  // Upper-case hex, a trailing CR and extra fields are accepted.
  std::string upper = line;
  for (size_t i = 41; i < 81; i++) upper[i] = toupper(upper[i]);
  DucoJob job2;
  CHECK(duco_parse_job(upper.c_str(), &job2));
  CHECK(memcmp(job.expected, job2.expected, 20) == 0);
  CHECK(duco_parse_job((line + "\r").c_str(), &job2));
  CHECK(duco_parse_job((line + ",extra").c_str(), &job2));
}

static void testRejectsMalformedJobs() {
  DucoJob job;
  std::string good = jobLine(LAST, 5, 10);
  const std::string bad[] = {
      "",
      "3.0",                                   // the version line
      "BAD,Wrong mining key",                  // a server error
      "BAD,Too many workers",
      good.substr(0, good.size() - 3),         // no difficulty
      good.substr(0, good.size() - 2) + "0",   // difficulty 0
      good.substr(0, good.size() - 2) + "x",   // difficulty not a number
      good.substr(0, good.size() - 2) + "99999999999",  // 100*diff overflows
      good.substr(1),                          // 39-char last hash
      std::string(LAST) + ",zz" + good.substr(43),  // expected hash not hex
      good + "junk",                           // garbage after difficulty
  };
  for (const std::string& line : bad) {
    bool ok = duco_parse_job(line.c_str(), &job);
    if (ok) printf("accepted malformed line: '%s'\n", line.c_str());
    CHECK(!ok);
  }
}

static void testSearchFindsPlantedNonce() {
  const uint32_t diff = 50;
  const uint32_t planted[] = {0, 1, 777, 100 * diff};  // both range ends
  for (uint32_t nonce : planted) {
    DucoJob job;
    CHECK(duco_parse_job(jobLine(LAST, nonce, diff).c_str(), &job));
    DucoResult r = duco_search(job, nullptr);
    CHECK(r.found);
    CHECK(r.nonce == nonce);
    CHECK(r.hashes == nonce + 1);
  }
  // An answer one past 100*diff is outside the range: every nonce is tried once.
  DucoJob job;
  CHECK(duco_parse_job(jobLine(LAST, 100 * diff + 1, diff).c_str(), &job));
  idleCalls = 0;
  DucoResult r = duco_search(job, countIdle);
  CHECK(!r.found);
  CHECK(r.hashes == 100 * diff + 1);
  CHECK(idleCalls >= 4);  // the watchdog is fed during a long search
}

static void testFeedback() {
  CHECK(duco_feedback("GOOD") == DUCO_ACCEPTED);
  CHECK(duco_feedback("BLOCK") == DUCO_ACCEPTED);
  CHECK(duco_feedback("BAD,Incorrect result") == DUCO_REJECTED);
  CHECK(duco_feedback("BAD") == DUCO_REJECTED);
  CHECK(duco_feedback("GOODBYE") == DUCO_REJECTED);
  CHECK(duco_feedback("") == DUCO_TIMEOUT);
}

static void testParsePool() {
  char host[64];
  uint16_t port = 0;
  CHECK(duco_parse_pool(
      "{\"ip\": \"51.15.127.80\", \"name\": \"node-1\", \"port\": 2813, \"success\": true}",
      host, sizeof host, &port));
  CHECK(strcmp(host, "51.15.127.80") == 0);
  CHECK(port == 2813);
  CHECK(!duco_parse_pool("", host, sizeof host, &port));
  CHECK(!duco_parse_pool("{\"success\":false,\"message\":\"busy\"}", host, sizeof host, &port));
  CHECK(!duco_parse_pool("{\"ip\":\"1.2.3.4\",\"port\":0}", host, sizeof host, &port));
  CHECK(!duco_parse_pool("{\"ip\":\"1.2.3.4\",\"port\":70000}", host, sizeof host, &port));
  char tiny[4];
  CHECK(!duco_parse_pool("{\"ip\":\"1.2.3.4\",\"port\":2813}", tiny, sizeof tiny, &port));
}

static void testRequestLines() {
  char buf[200];
  duco_job_request(buf, sizeof buf, "alice", "key1");
  CHECK(strcmp(buf, "JOB,alice,ESP8266H,key1\n") == 0);
  duco_result_line(buf, sizeof buf, 42, 1234, "rig", "a1b2c3", 7);
  CHECK(strcmp(buf, "42,1234," DUCO_SOFTWARE ",rig,DUCOIDa1b2c3,7\n") == 0);
}

int main() {
  testParseJob();
  testRejectsMalformedJobs();
  testSearchFindsPlantedNonce();
  testFeedback();
  testParsePool();
  testRequestLines();
  if (failures) {
    printf("%d check(s) FAILED\n", failures);
    return 1;
  }
  printf("all checks passed\n");
  return 0;
}
