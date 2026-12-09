// Duino-Coin (DUCO-S1) job parsing and nonce search.
// No Arduino types here, so test/test_duco.cpp can build it on a PC.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define DUCO_SOFTWARE "personal-DUCO-miner 1.0"

struct DucoJob {
  char lastHash[41];     // 40 hex chars + NUL
  uint8_t expected[20];  // the expected SHA-1, decoded
  uint32_t diff;         // the answer nonce is in 0..100*diff
};

struct DucoResult {
  bool found;
  uint32_t nonce;
  uint32_t hashes;  // hashes computed, for the hash rate
};

enum DucoFeedback { DUCO_ACCEPTED, DUCO_REJECTED, DUCO_TIMEOUT };

// "lastHash,expectedHash,diff". False for anything else (version line, "BAD,...").
bool duco_parse_job(const char* line, DucoJob* job);

// Tries nonces 0..100*diff in order. Calls idle() now and then (feed the watchdog); idle may be null.
DucoResult duco_search(const DucoJob& job, void (*idle)());

// GOOD and BLOCK are accepted, "" is a read timeout, anything else is rejected.
DucoFeedback duco_feedback(const char* line);

// Reads "ip" and "port" from the getPool JSON answer.
bool duco_parse_pool(const char* json, char* host, size_t hostSize, uint16_t* port);

void duco_job_request(char* buf, size_t size, const char* user, const char* miningKey);
void duco_result_line(char* buf, size_t size, uint32_t nonce, uint32_t hashrate,
                      const char* rig, const char* chipId, unsigned walletId);
