#!/bin/sh
# Сборка через cmake; промежуточные файлы удаляются, host_* остаются.
set -e
cd "$(dirname "$0")"
trap 'rm -rf build' EXIT
rm -rf build
cmake -S . -B build
cmake --build build
