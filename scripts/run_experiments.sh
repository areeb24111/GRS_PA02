#!/usr/bin/env bash
#
# run_experiments.sh
# Compile and run automated experiments across server versions, message sizes and thread counts.
# Requirements:
#  - Must be run as root (sudo) because ip netns and perf are used.
#
# Output:
#  - CSV files placed in data/raw_csv/
#
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

# Ensure namespaces exist
if ! ip netns list | grep -q ns_server; then
  echo "Network namespaces not found. Run scripts/setup_ns.sh as root first."
  exit 1
fi

# Build binaries
echo "Compiling..."
make

# Experiment configuration
PORT=9000
DURATION=10                   # seconds per experiment (change as needed)
MESSAGE_SIZES=(1024 4096 16384 65536)  # bytes: 1KB, 4KB, 16KB, 64KB
THREAD_COUNTS=(1 2 4 8)
VERSIONS=("server_a1" "server_a2" "server_a3")

OUTDIR="data/raw_csv"
mkdir -p "$OUTDIR"

# perf events to record
PERF_EVENTS="cycles,instructions,cache-references,cache-misses,context-switches"

for ver in "${VERSIONS[@]}"; do
  if [ ! -x "./${ver}" ]; then
    echo "Binary ./${ver} not found or not executable. Ensure compilation succeeded."
    exit 1
  fi

  for msize in "${MESSAGE_SIZES[@]}"; do
    for th in "${THREAD_COUNTS[@]}"; do
      timestamp=$(date +%s)
      out_prefix="${OUTDIR}/${ver}_ms${msize}_th${th}_${timestamp}"
      echo "=== Running ${ver} message_size=${msize} threads=${th} ==="

      # start server in server namespace
      ip netns exec ns_server ././${ver} ${PORT} ${msize} > "${out_prefix}_server.log" 2>&1 &
      SERVER_PID=$!
      # Note: SERVER_PID is the pid in the current (host) namespace; ip netns exec spawns a process that is visible here.

      # give server time to start
      sleep 1

      # start perf monitoring against the server pid for the duration of the experiment
      # use perf stat -p <pid> -- sleep <duration>
      perf_out="${out_prefix}_perf.txt"
      sudo perf stat -e ${PERF_EVENTS} -p ${SERVER_PID} -- sleep $((DURATION + 1)) > "${perf_out}" 2>&1 &

      PERF_PID=$!

      # Run client inside ns_client; capture CSV output
      client_out="${out_prefix}_client.csv"
      ip netns exec ns_client ./client 10.0.0.1 ${PORT} ${th} ${DURATION} ${msize} > "${client_out}" 2>&1

      # wait for perf to finish
      wait ${PERF_PID} || true

      # kill the server after experiment
      kill ${SERVER_PID} 2>/dev/null || true
      wait ${SERVER_PID} 2>/dev/null || true

      echo "Finished experiment. Files:"
      echo "  ${perf_out}"
      echo "  ${client_out}"
      echo "  ${out_prefix}_server.log"
      echo

      # short cooldown
      sleep 1
    done
  done
done

echo "All experiments done. CSVs are in ${OUTDIR}."

