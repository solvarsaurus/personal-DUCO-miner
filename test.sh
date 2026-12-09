#!/bin/sh
# Host test for the job parser and nonce search. Needs g++ and OpenSSL (libssl-dev).
set -e
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
g++ -std=c++17 -Wall -Wextra -Werror -O2 -o "$out/test_duco" test/test_duco.cpp DUCO_miner/duco.cpp -lcrypto
"$out/test_duco"
