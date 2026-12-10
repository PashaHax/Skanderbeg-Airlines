#!/bin/bash
# Compiles the flight computer firmware for your laptop and runs the scenario tests.
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -I. -w sim_test.cpp -o sim_test
./sim_test
g++ -std=c++17 -I. -w engine_demo_test.cpp -o engine_demo_test
./engine_demo_test
g++ -std=c++17 -I. -w exhibit_test.cpp -o exhibit_test
./exhibit_test
