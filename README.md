<p align="center">
  <img src="docs/assets/logo.jpg" alt="Logo: the letter S with an ESP32 board, wires and an SSD" width="180">
</p>

<h1 align="center">ESP8266 Duino-Coin Miner (learning project)</h1>
<p align="center"><b>A Duino-Coin miner for the ESP8266, written to learn the DUCO-S1 protocol.</b></p>

<p align="center">
  <img alt="ESP8266" src="https://img.shields.io/badge/board-ESP8266-E7352C?logo=espressif&logoColor=white">
  <img alt="Arduino" src="https://img.shields.io/badge/framework-Arduino-00878F?logo=arduino&logoColor=white">
  <img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-green">
  <img alt="Status: experiment" src="https://img.shields.io/badge/status-experiment-orange">
</p>

> **Status: experiment.** The protocol follows the official ESP8266 miner, and this firmware compiles with the ESP8266 core, but it has not yet been run on a board; see *Known issues*. [Duino-Coin](https://duinocoin.com/) is a hobby coin made for small boards. It has little monetary value.

## What this is

Firmware for an ESP8266 that:

1. Joins your WiFi (station mode only). It restarts the board after 30 s without a connection.
2. Asks `https://server.duinocoin.com/getPool` which node to use. If that fails it uses `server.duinocoin.com:2813`.
3. Connects to the node over TCP, reads the server version line, and keeps the socket open.
4. Sends `JOB,<user>,ESP8266H,<mining key>` and reads a job: a previous hash, an expected hash and a difficulty. Any other line (for example `BAD,...`) is printed and the miner reconnects.
5. Tries nonces 0, 1, 2, ... up to `100 x difficulty`. For each one it computes `SHA1(previous hash + nonce)` and compares it with the expected hash.
6. Sends `<nonce>,<hash rate>,<software>,<rig>,DUCOID<chip id>,<wallet id>` and reads the answer. `GOOD` and `BLOCK` count as accepted, `BAD` as rejected, no answer within 15 s as a timeout. It prints one status line per share to the serial port.

## How it works

```mermaid
flowchart TD
  subgraph Start["setup() and start of loop()"]
    W[Join WiFi, station mode] --> WC{Connected within 30 s?}
    WC -- no --> RS[Restart the board]
  end
  subgraph Connect["Connect to a node"]
    GP["getPool over HTTPS"] --> GPOK{ip and port parsed?}
    GPOK -- no --> FB["Fallback server.duinocoin.com:2813"]
    GPOK -- yes --> TCP[TCP connect]
    FB --> TCP
    TCP --> VER{Version line read?}
    VER -- no --> WAIT[Wait 5 s]
  end
  subgraph Mine["loop(): one job per pass, socket stays open"]
    JOB["Send JOB,user,ESP8266H,key"] --> JL{Valid job line?}
    JL -- no --> DROP[Print it, close, wait 5 s]
    JL -- yes --> SHA["SHA-1 search: nonce 0 .. 100 x diff"]
    SHA --> HIT{Hash matched?}
    HIT -- no --> JOB
    HIT -- yes --> RES[Send nonce, hash rate, rig, chip id]
    RES --> FBK{Answer?}
    FBK -- "GOOD / BLOCK" --> ACC[Count accepted] --> JOB
    FBK -- BAD --> REJ[Count rejected] --> JOB
    FBK -- "none in 15 s" --> TO[Count timeout, close]
  end
  WC -- yes --> GP
  VER -- yes --> JOB
  WAIT --> GP
  DROP --> GP
  TO --> GP
  PP[Duino-Coin pool picker] -.-> GP
  NODE[Duino-Coin node] -.-> TCP
```

## Why the nonces are tried in order

An earlier version tried a "Dijkstra" nonce order to find shares faster. It cannot work: the server picks the answer uniformly at random, so every search order needs the same number of hashes on average. [DUINO_DIJKSTRA_SETUP.md](DUINO_DIJKSTRA_SETUP.md) explains why it was removed.

## Hardware and software

- An ESP8266 board (NodeMCU, Wemos D1 mini or similar) and a USB cable
- Arduino IDE or arduino-cli with the ESP8266 core. No other library: SHA-1 comes from BearSSL in the core.

## Set it up

1. In the `DUCO_miner` folder, copy `secrets.example.h` to `secrets.h`. Set your WiFi name and password, your Duino-Coin user name and your mining key. `secrets.h` is in `.gitignore`; never commit it.
2. Open `DUCO_miner/DUCO_miner.ino`, select your ESP8266 board and upload.
3. Open the serial monitor at 115200 baud.

## Test

The job parser, the nonce search and the request lines are in `DUCO_miner/duco.cpp`, which builds on a PC. The test needs `g++` and OpenSSL (`libssl-dev`):

```
./test.sh
```

It parses a sample job, finds a nonce it planted, checks the hash count, rejects malformed job lines and classifies the server answers. It prints `all checks passed` and exits 0.

## Known issues

- The firmware compiles with no warnings in the sketch (arduino-cli 1.6.0, ESP8266 core 3.1.2, NodeMCU board), but it has not been run on a board. Only `duco.cpp` is tested, on a PC.
- From the official source, not tested against the live server: the fallback port 2813, the `ESP8266H` difficulty tier, and `None` as the mining key for accounts without one.
- The pool lookup does not check the HTTPS certificate. The official miner does the same. The mining protocol itself is plain TCP.

## Layout

```
DUCO_miner/                          the Arduino sketch folder
  DUCO_miner.ino                     WiFi, pool connection and main loop
  duco.h, duco.cpp                   job parsing, nonce search, protocol lines (no Arduino types)
  secrets.example.h                  template for secrets.h
test/test_duco.cpp                   host test; run ./test.sh
DUINO_DIJKSTRA_SETUP.md   why the nonce-order experiment was removed
LICENSE                   MIT
```

## License

MIT. See [LICENSE](LICENSE).
