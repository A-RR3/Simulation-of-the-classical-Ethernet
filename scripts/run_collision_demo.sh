#!/bin/sh

set -eu

BUS_PORT=9002
OUT_DIR="scenarios_result/collision"

mkdir -p "$OUT_DIR"
rm -f "$OUT_DIR"/*.log

./bus "$BUS_PORT" "$OUT_DIR/bus.log" &
BUS_PID=$!

sleep 1

./station 3 9123 127.0.0.1 "$BUS_PORT" scenarios/collision/station3.txt "$OUT_DIR/station3.log" &
S3_PID=$!

sleep 1

./station 1 9121 127.0.0.1 "$BUS_PORT" scenarios/collision/station1.txt "$OUT_DIR/station1.log" &
S1_PID=$!
./station 2 9122 127.0.0.1 "$BUS_PORT" scenarios/collision/station2.txt "$OUT_DIR/station2.log" &
S2_PID=$!

wait "$S1_PID"
wait "$S2_PID"
wait "$S3_PID"

kill "$BUS_PID" 2>/dev/null || true
wait "$BUS_PID" 2>/dev/null || true

echo "Collision scenario completed. Logs are in $OUT_DIR"
