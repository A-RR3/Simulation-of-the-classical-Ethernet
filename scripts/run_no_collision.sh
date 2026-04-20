#!/bin/sh

set -eu

BUS_PORT=9001
OUT_DIR="scenarios_result/no_collision"

mkdir -p "$OUT_DIR"
rm -f "$OUT_DIR"/*.log

./bus "$BUS_PORT" "$OUT_DIR/bus.log" &
BUS_PID=$!

sleep 1

./station 2 9112 127.0.0.1 "$BUS_PORT" scenarios/no_collision/station2.txt "$OUT_DIR/station2.log" &
S2_PID=$!
./station 3 9113 127.0.0.1 "$BUS_PORT" scenarios/no_collision/station3.txt "$OUT_DIR/station3.log" &
S3_PID=$!

sleep 1

./station 1 9111 127.0.0.1 "$BUS_PORT" scenarios/no_collision/station1.txt "$OUT_DIR/station1.log" &
S1_PID=$!

wait "$S1_PID"
wait "$S2_PID"
wait "$S3_PID"

kill "$BUS_PID" 2>/dev/null || true
wait "$BUS_PID" 2>/dev/null || true

echo "No-collision scenario completed. Logs are in $OUT_DIR"
