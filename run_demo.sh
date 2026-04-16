#!/bin/sh

set -eu

BUS_PORT=9000

rm -f bus.log station1.log station2.log station3.log

./bus "$BUS_PORT" bus.log &
BUS_PID=$!

sleep 1

./station 1 9101 127.0.0.1 "$BUS_PORT" inputs/station1.txt station1.log &
S1_PID=$!
./station 2 9102 127.0.0.1 "$BUS_PORT" inputs/station2.txt station2.log &
S2_PID=$!
./station 3 9103 127.0.0.1 "$BUS_PORT" inputs/station3.txt station3.log &
S3_PID=$!

wait "$S1_PID"
wait "$S2_PID"
wait "$S3_PID"

kill "$BUS_PID" 2>/dev/null || true
wait "$BUS_PID" 2>/dev/null || true

echo "Simulation complete. Logs:"
echo "  bus.log"
echo "  station1.log"
echo "  station2.log"
echo "  station3.log"
