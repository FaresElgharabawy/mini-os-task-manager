#!/bin/sh
set -e
cd "$(dirname "$0")/.."
ROOT=$(pwd)
mkdir -p evidence
make -s all
mkdir -p /tmp/phase-run
run_one() {
  name=$1
  bin=$2
  dir=/tmp/phase-run/$name
  rm -rf "$dir"
  mkdir -p "$dir"
  printf 'running %s\n' "$bin"
  if [ "$name" = "phase1" ]; then
    ( cd "$dir" && "$ROOT/$bin" < "$ROOT/scripts/demo-phase1.txt" ) > "evidence/$name.log" 2>&1
  else
    ( cd "$dir" && "$ROOT/$bin" ) > "evidence/$name.log" 2>&1
  fi
  if [ -f "$dir/phase3_report.txt" ]; then cp "$dir/phase3_report.txt" "evidence/phase3_report.txt"; fi
  if [ -f "$dir/phase4_report.txt" ]; then cp "$dir/phase4_report.txt" "evidence/phase4_report.txt"; fi
}
run_one phase1 phase1_processes
run_one phase2 phase2_ipc_threads
run_one phase3 phase3_scheduling_memory_storage
run_one phase4 phase4_integration
printf 'zombie check:\n'
ps -eo stat,pid,ppid,comm | grep -w Z | grep -E 'phase[1-4]_' || printf 'no zombie processes left by the phase runs\n'
