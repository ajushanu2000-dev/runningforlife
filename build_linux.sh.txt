#!/usr/bin/env bash
set -e
g++ -std=c++17 -O2 -Wall -Wextra -pthread main.cpp -o RunningForLife
echo "Built ./RunningForLife — run ./RunningForLife to play!"
