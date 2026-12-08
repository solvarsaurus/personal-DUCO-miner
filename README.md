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

> **Status: experiment.** In its current form the miner does not find shares; see *Known issues*. [Duino-Coin](https://duinocoin.com/) is a hobby coin made for small boards. It has little monetary value.

## What this is

Firmware for an ESP8266 that:

1. Joins your WiFi with the name and password set in the source.
2. Connects to a Duino-Coin server over TCP and asks for a job. A job is a previous hash, an expected hash and a difficulty.
3. Searches nonces from 0 to `100 x difficulty`. For each one it computes `SHA1(previous hash + nonce)` and compares it with the expected hash.
4. Sends the matching nonce and its hash rate back, reads the server's answer, and prints statistics to the serial port every 15 seconds.

## The "Dijkstra" experiment

Before each search the code picks a start nonce with a small graph search named after Dijkstra's algorithm, and tries the 1000 nonces after it first. The idea was to learn "good" nonce ranges.

**It cannot work, and this repo keeps it as a lesson.** The server picks the answer nonce uniformly at random for every job. When the answer is equally likely anywhere in the range, every search order needs, on average, the same number of hashes: half the range. Earlier jobs carry no information about the next one. The notes in [DUINO_DIJKSTRA_SETUP.md](DUINO_DIJKSTRA_SETUP.md) describe the original idea.

## Hardware and software

- An ESP8266 board (NodeMCU, Wemos D1 mini or similar) and a USB cable
- Arduino IDE or arduino-cli with the ESP8266 core
- Library: [Crypto](https://github.com/rweather/arduinolibs) by Rhys Weatherley, for `SHA1.h`

## Set it up

1. In `ESP8266_duino_dijkstra_miner.ino` set `ssid`, `password` and `ducoUser` (your Duino-Coin user name). Do not commit your real WiFi password.
2. Select your ESP8266 board and upload.
3. Open the serial monitor at 115200 baud.

## Known issues

These were found in a code review and are being fixed:

- The server sends a version line first. The code reads that line as the job, drops it, and never mines.
- The request lines have no line ending and no mining-key field.
- The reported hash rate assumes the search started at nonce 0, so it can be far too high.
- A share that also finds a block (`BLOCK`) and a read timeout are both counted as rejected.

## Layout

```
ESP8266_duino_dijkstra_miner.ino   the firmware
DUINO_DIJKSTRA_SETUP.md            notes on the nonce-ordering idea
LICENSE                            MIT
```

## License

MIT. See [LICENSE](LICENSE).
