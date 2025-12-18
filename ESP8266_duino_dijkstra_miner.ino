// ESP8266 Duino-Coin Dijkstra-Optimized Miner
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>
#include <Crypto.h>
#include <SHA1.h>

// Dijkstra optimization structures
#define MAX_NODES 12
struct NonceNode {
  uint32_t nonce;
  uint32_t distance;
  bool visited;
  uint8_t hashPrefix[4];
  bool successful;
};

NonceNode nonceGraph[MAX_NODES];
int currentNodeIndex = 0;

const char* ssid = "YOUR_WIFI";
const char* password = "YOUR_PASSWORD";
const char* ducoUser = "your_username";
const char* rigName = "ESP8266_Dijkstra";

WiFiClient client;
String job = "";
String result = "";
unsigned long shares = 0;
unsigned long rejectedShares = 0;
float hashrate = 0;
unsigned long totalHashes = 0;

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== Duino-Coin Dijkstra Miner v2.0 ===");
  
  initializeNonceGraph();
  
  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  
  Serial.println("🎯 Duino-Coin Dijkstra Miner Started!");
  Serial.println("IP: " + WiFi.localIP().toString());
}

void loop() {
  if (client.connect("server.duinocoin.com", 2813)) {
    Serial.println("✅ Connected to Duino-Coin pool");
    
    client.print("JOB," + String(ducoUser) + ",ESP8266");
    job = client.readStringUntil('\n');
    
    if (job.length() > 10) {
      int comma1 = job.indexOf(',');
      int comma2 = job.indexOf(',', comma1 + 1);
      
      String lastHash = job.substring(0, comma1);
      String expectedHash = job.substring(comma1 + 1, comma2);
      int difficulty = job.substring(comma2 + 1).toInt();
      
      Serial.printf("🔨 Mining: difficulty %d\n", difficulty);
      
      // Dijkstra-optimized mining
      unsigned long startTime = micros();
      int foundNonce = dijkstraOptimizedMining(lastHash, expectedHash, difficulty);
      
      if (foundNonce != -1) {
        unsigned long endTime = micros();
        hashrate = 1000000.0 / (endTime - startTime) * foundNonce;
        
        client.print(String(foundNonce) + "," + String(hashrate) + ",ESP8266 Dijkstra");
        
        String feedback = client.readStringUntil('\n');
        if (feedback == "GOOD") {
          shares++;
          updateNonceGraph(foundNonce, true);
          Serial.printf("💎 Share accepted! Total: %lu\n", shares);
        } else {
          rejectedShares++;
          updateNonceGraph(foundNonce, false);
          Serial.printf("❌ Share rejected! Total rejected: %lu\n", rejectedShares);
        }
      }
    }
    client.stop();
  }
  
  printStats();
  delay(1000);
}

int dijkstraOptimizedMining(String lastHash, String expectedHash, int difficulty) {
  uint32_t maxNonce = difficulty * 100 + 1;
  uint32_t optimizedStart = dijkstraOptimizedNonce(maxNonce);
  
  // Try optimized range first
  for (uint32_t nonce = optimizedStart; nonce < min(optimizedStart + 1000, maxNonce); nonce++) {
    totalHashes++;
    result = sha1Hash(lastHash + String(nonce));
    
    if (result == expectedHash) {
      return nonce;
    }
    
    if (nonce % 100 == 0) {
      updateNonceGraph(nonce, false);
      yield();
    }
  }
  
  // Fallback to sequential if optimized range fails
  for (uint32_t nonce = 0; nonce < maxNonce; nonce++) {
    if (nonce >= optimizedStart && nonce < optimizedStart + 1000) continue;
    
    totalHashes++;
    result = sha1Hash(lastHash + String(nonce));
    
    if (result == expectedHash) {
      return nonce;
    }
    
    if (nonce % 200 == 0) yield();
  }
  
  return -1;
}

uint32_t dijkstraOptimizedNonce(uint32_t maxNonce) {
  // Initialize distances
  for (int i = 0; i < MAX_NODES; i++) {
    nonceGraph[i].distance = 0xFFFFFFFF;
    nonceGraph[i].visited = false;
  }
  
  nonceGraph[0].distance = 0;
  
  // Find shortest path to promising nonce ranges
  for (int count = 0; count < MAX_NODES - 1; count++) {
    int minIndex = findMinDistance();
    if (minIndex == -1) break;
    
    nonceGraph[minIndex].visited = true;
    updateAdjacentNodes(minIndex, maxNonce);
  }
  
  return findBestNonce(maxNonce);
}

int findMinDistance() {
  uint32_t min = 0xFFFFFFFF;
  int minIndex = -1;
  
  for (int i = 0; i < MAX_NODES; i++) {
    if (!nonceGraph[i].visited && nonceGraph[i].distance < min) {
      min = nonceGraph[i].distance;
      minIndex = i;
    }
  }
  return minIndex;
}

void updateAdjacentNodes(int nodeIndex, uint32_t maxNonce) {
  uint32_t baseNonce = nonceGraph[nodeIndex].nonce;
  
  for (int i = 0; i < MAX_NODES; i++) {
    if (!nonceGraph[i].visited && nonceGraph[i].nonce < maxNonce) {
      uint32_t nonceDiff = abs((int32_t)(nonceGraph[i].nonce - baseNonce));
      uint32_t hashSimilarity = calculateHashSimilarity(baseNonce, nonceGraph[i].nonce);
      uint32_t successBonus = nonceGraph[i].successful ? 500 : 0;
      
      uint32_t newDistance = nonceGraph[nodeIndex].distance + nonceDiff - hashSimilarity - successBonus;
      
      if (newDistance < nonceGraph[i].distance) {
        nonceGraph[i].distance = newDistance;
      }
    }
  }
}

uint32_t calculateHashSimilarity(uint32_t nonce1, uint32_t nonce2) {
  uint8_t hash1[4], hash2[4];
  
  for (int i = 0; i < 4; i++) {
    hash1[i] = (nonce1 >> (i * 8)) & 0xFF;
    hash2[i] = (nonce2 >> (i * 8)) & 0xFF;
  }
  
  uint32_t similarity = 0;
  for (int i = 0; i < 4; i++) {
    similarity += (hash1[i] == hash2[i]) ? 800 : 0;
    similarity += (abs(hash1[i] - hash2[i]) < 32) ? 200 : 0;
  }
  
  return similarity;
}

uint32_t findBestNonce(uint32_t maxNonce) {
  uint32_t bestNonce = random(maxNonce / 4);
  uint32_t minDistance = 0xFFFFFFFF;
  
  for (int i = 0; i < MAX_NODES; i++) {
    if (nonceGraph[i].distance < minDistance && nonceGraph[i].nonce < maxNonce) {
      minDistance = nonceGraph[i].distance;
      bestNonce = nonceGraph[i].nonce;
    }
  }
  
  return bestNonce;
}

void updateNonceGraph(uint32_t nonce, bool successful) {
  int index = currentNodeIndex % MAX_NODES;
  
  nonceGraph[index].nonce = nonce;
  nonceGraph[index].distance = successful ? 0 : 1000;
  nonceGraph[index].visited = false;
  nonceGraph[index].successful = successful;
  
  // Store hash prefix for pattern analysis
  for (int i = 0; i < 4; i++) {
    nonceGraph[index].hashPrefix[i] = (nonce >> (i * 8)) & 0xFF;
  }
  
  currentNodeIndex++;
}

void initializeNonceGraph() {
  for (int i = 0; i < MAX_NODES; i++) {
    nonceGraph[i].nonce = random(0xFFFFFFFF);
    nonceGraph[i].distance = 0xFFFFFFFF;
    nonceGraph[i].visited = false;
    nonceGraph[i].successful = false;
    memset(nonceGraph[i].hashPrefix, 0, 4);
  }
  currentNodeIndex = 0;
  Serial.println("🔗 Dijkstra nonce graph initialized");
}

String sha1Hash(String input) {
  SHA1 sha1;
  uint8_t hash[20];
  
  sha1.reset();
  sha1.update(input.c_str(), input.length());
  sha1.finalize(hash, 20);
  
  String result = "";
  for (int i = 0; i < 20; i++) {
    if (hash[i] < 16) result += "0";
    result += String(hash[i], HEX);
  }
  
  return result;
}

void printStats() {
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate >= 15000) {
    float dijkstraEfficiency = calculateDijkstraEfficiency();
    float acceptanceRate = shares > 0 ? (float)shares / (shares + rejectedShares) * 100 : 0;
    
    Serial.printf("📊 Stats: %.0f H/s | Hashes: %lu | Shares: %lu/%lu | Accept: %.1f%% | Dijkstra: %.1f%%\n", 
                  hashrate, totalHashes, shares, rejectedShares, acceptanceRate, dijkstraEfficiency);
    lastUpdate = millis();
  }
}

float calculateDijkstraEfficiency() {
  int optimizedNodes = 0;
  for (int i = 0; i < MAX_NODES; i++) {
    if (nonceGraph[i].distance < 0xFFFFFFFF) {
      optimizedNodes++;
    }
  }
  return (float)optimizedNodes / MAX_NODES * 100.0;
}