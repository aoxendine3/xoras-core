#!/bin/bash
echo "Compiling Xoras HFT Engine (C++)..."
g++ -O3 -march=native -o xoras_hft_engine xoras_hft_core.cpp
echo "Compilation Complete."
