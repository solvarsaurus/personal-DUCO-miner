// Duino-Coin miner for the ESP8266.
// The protocol follows the official ESP8266 miner (revoxhere/duino-coin, ESP_Code/MiningJob.h).
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>

#include "duco.h"
#include "secrets.h"  // copy secrets.example.h to secrets.h and fill it in

const char* RIG_NAME = "ESP8266";
const char* POOL_PICKER = "https://server.duinocoin.com/getPool";
const char* FALLBACK_HOST = "server.duinocoin.com";
const uint16_t FALLBACK_PORT = 2813;
const unsigned long READ_TIMEOUT_MS = 15000;

WiFiClient pool;
String chipId;
unsigned walletId;
unsigned long accepted = 0, rejected = 0, timeouts = 0, totalHashes = 0;

void joinWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);  // do not also run the access point
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > 30000) {
      Serial.println("WiFi: no connection after 30 s, restarting");
      ESP.restart();
    }
    delay(500);
  }
  Serial.println("WiFi: connected, IP " + WiFi.localIP().toString());
}

// Asks the pool picker which node to use, like the official miner does.
bool lookupPool(char* host, size_t hostSize, uint16_t* port) {
  BearSSL::WiFiClientSecure tls;
  // No certificate check, as in the official miner. A forged answer can only send us to
  // another node, and the mining protocol is plain TCP anyway.
  tls.setInsecure();
  HTTPClient http;
  if (!http.begin(tls, POOL_PICKER)) return false;
  bool ok = http.GET() == HTTP_CODE_OK && duco_parse_pool(http.getString().c_str(), host, hostSize, port);
  http.end();
  return ok;
}

bool connectPool() {
  char host[64];
  uint16_t port;
  if (!lookupPool(host, sizeof host, &port)) {
    Serial.println("Pool picker failed, using the fallback node");
    strcpy(host, FALLBACK_HOST);
    port = FALLBACK_PORT;
  }
  Serial.printf("Pool: connecting to %s:%u\n", host, port);
  if (!pool.connect(host, port)) return false;
  pool.setTimeout(READ_TIMEOUT_MS);
  String version = pool.readStringUntil('\n');  // the server sends its version first
  if (version.length() == 0) {
    pool.stop();
    return false;
  }
  Serial.println("Pool: server version " + version);
  return true;
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n" DUCO_SOFTWARE);
  chipId = String(ESP.getChipId(), HEX);
  walletId = random(0, 2811);  // the official miner sends this so the wallet can group miners
  joinWifi();
}

void loop() {
  joinWifi();
  if (!pool.connected() && !connectPool()) {
    delay(5000);
    return;
  }

  char line[160];
  duco_job_request(line, sizeof line, DUCO_USER, MINING_KEY);
  pool.print(line);
  String jobLine = pool.readStringUntil('\n');
  DucoJob job;
  if (!duco_parse_job(jobLine.c_str(), &job)) {
    Serial.println("Pool: not a job: '" + jobLine + "'");  // a timeout or an error such as "BAD,..."
    pool.stop();
    delay(5000);
    return;
  }

  unsigned long start = micros();
  DucoResult r = duco_search(job, yield);
  unsigned long us = micros() - start;
  totalHashes += r.hashes;
  if (!r.found) {
    Serial.println("No nonce matched the job; asking for a new one");
    return;
  }
  uint32_t hashrate = us ? (uint32_t)((uint64_t)r.hashes * 1000000 / us) : 0;

  duco_result_line(line, sizeof line, r.nonce, hashrate, RIG_NAME, chipId.c_str(), walletId);
  pool.print(line);
  String feedback = pool.readStringUntil('\n');
  switch (duco_feedback(feedback.c_str())) {
    case DUCO_ACCEPTED: accepted++; break;
    case DUCO_REJECTED: rejected++; break;
    case DUCO_TIMEOUT:
      timeouts++;
      feedback = "(no answer)";
      pool.stop();
      break;
  }
  Serial.printf("%s | diff %lu, nonce %lu, %lu H/s | accepted %lu, rejected %lu, timeouts %lu, hashes %lu\n",
                feedback.c_str(), (unsigned long)job.diff, (unsigned long)r.nonce,
                (unsigned long)hashrate, accepted, rejected, timeouts, totalHashes);
}
