#!/bin/bash
# Compilation script for the Xoras HFT C++ Shared Memory Execution Engine

echo "Compiling C++ POSIX Shared Memory BNN Engine..."
clang++ -O3 -std=c++11 xoras_hft_shm_engine.cpp -o xoras_hft_shm_engine

if [ $? -eq 0 ]; then
    echo "Compilation successful: ./xoras_hft_shm_engine"
else
    echo "Compilation failed."
    exit 1
fi
