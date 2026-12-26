#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
clang++ -O3 -std=c++20 -pthread -march=x86-64-v3 handoff.cpp -o handoff
echo "game,render,frames,median_us,p99_us,p999_us,wake_p99_us,game_migrations,render_migrations,check" >handoff.csv
for f in 0 1 2 0 2 1 2 1 0 1 2 0 2 0 1 1 0 2; do
    case $f in
        0) game=-1; render=-1;;
        1) game=2; render=0;;
        2) game=2; render=5;;
    esac
    nice -n 15 perf stat --append -o handoff.perf -e task-clock,cycles:u,instructions:u,context-switches,cpu-migrations -- ./handoff "$game" "$render" 1400 | tee -a handoff.csv
done
