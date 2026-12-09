<h1 align="center">ESP8266 Duino-Coin Miner (learning project)</h1>

<p align="center">
  <b>A Duino-Coin miner for the ESP8266, written to learn the DUCO-S1 protocol.</b>
</p>

<p align="center">
  <img alt="ESP8266" src="https://img.shields.io/badge/board-ESP8266-E7352C?logo=espressif&logoColor=white">
  <img alt="Arduino" src="https://img.shields.io/badge/framework-Arduino-00878F?logo=arduino&logoColor=white">
  <img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-green">
  <img alt="Status: experiment" src="https://img.shields.io/badge/status-experiment-orange">
</p>

> **Status: experiment.** The protocol follows the official ESP8266 miner, but this firmware has not yet been built or run on a board; see *Known issues*. [Duino-Coin](https://duinocoin.com/) is a hobby coin made for small boards. It has little monetary value.

## What this is

Firmware for an ESP8266 that:

1. Joins your WiFi (station mode only). It restarts the board after 30 s without a connection.
2. Asks `https://server.duinocoin.com/getPool` which node to use. If that fails it uses `server.duinocoin.com:2813`.
3. Connects to the node over TCP, reads the server version line, and keeps the socket open.
4. Sends `JOB,<user>,ESP8266H,<mining key>` and reads a job: a previous hash, an expected hash and a difficulty. Any other line (for example `BAD,...`) is printed and the miner reconnects.
5. Tries nonces 0, 1, 2, ... up to `100 x difficulty`. For each one it computes `SHA1(previous hash + nonce)` and compares it with the expected hash.
6. Sends `<nonce>,<hash rate>,<software>,<rig>,DUCOID<chip id>,<wallet id>` and reads the answer. `GOOD` and `BLOCK` count as accepted, `BAD` as rejected, no answer within 15 s as a timeout. It prints one status line per share to the serial port.

## Why the nonces are tried in order

An earlier version tried a "Dijkstra" nonce order to find shares faster. It cannot work: the server picks the answer uniformly at random, so every search order needs the same number of hashes on average. [DUINO_DIJKSTRA_SETUP.md](DUINO_DIJKSTRA_SETUP.md) explains why it was removed.

## Hardware and software

- An ESP8266 board (NodeMCU, Wemos D1 mini or similar) and a USB cable
- Arduino IDE or arduino-cli with the ESP8266 core. No other library: SHA-1 comes from BearSSL in the core.

## Set it up

1. Copy `secrets.example.h` to `secrets.h`. Set your WiFi name and password, your Duino-Coin user name and your mining key. `secrets.h` is in `.gitignore`; never commit it.
2. Open `personal-DUCO-miner.ino`, select your ESP8266 board and upload.
3. Open the serial monitor at 115200 baud.

## Test

The job parser, the nonce search and the request lines are in `duco.cpp`, which builds on a PC. The test needs `g++` and OpenSSL (`libssl-dev`):

```
./test.sh
```

It parses a sample job, finds a nonce it planted, checks the hash count, rejects malformed job lines and classifies the server answers. It prints `all checks passed` and exits 0.

## Known issues

- The firmware has not been compiled with the ESP8266 core or run on a board. Only `duco.cpp` is tested, on a PC.
- From the official source, not tested against the live server: the fallback port 2813, the `ESP8266H` difficulty tier, and `None` as the mining key for accounts without one.
- The pool lookup does not check the HTTPS certificate. The official miner does the same. The mining protocol itself is plain TCP.

## Layout

```
personal-DUCO-miner.ino   WiFi, pool connection and main loop
duco.h, duco.cpp          job parsing, nonce search, protocol lines (no Arduino types)
secrets.example.h         template for secrets.h
test/test_duco.cpp        host test; run ./test.sh
DUINO_DIJKSTRA_SETUP.md   why the nonce-order experiment was removed
LICENSE                   MIT
```

## License

MIT. See [LICENSE](LICENSE).
