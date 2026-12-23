#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
g++ -std=c++17 -O2 -Wall -Werror -pthread src/*.cpp -o lab3
echo "Build OK: ./lab3"
