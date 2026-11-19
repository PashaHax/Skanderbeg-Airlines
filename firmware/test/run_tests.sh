#!/bin/bash
# Compiles the flight computer firmware for your laptop and runs the scenario tests.
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -I. -w sim_test.cpp -o sim_test
./sim_test
