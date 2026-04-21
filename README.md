# CSMA/CD Ethernet Simulation

This project simulates the classical Ethernet CSMA/CD protocol in C by using:

- `bus`: the Communication Bus Process (CBP)
- `station`: the Station Process (SP)
- UDP sockets for inter-process and inter-machine communication
- `select()` for timed waiting and interrupt-like behavior
- small carrier-sense requests to the bus before each transmission attempt, and then sends each frame as two parts.

## Files

- `bus.c`: implements the CBP
- `station.c`: implements one SP process
- `common.h`: describe socket waiting, message sending, and logging support
- `inputs/`: sample simulation input files
- `scenarios/`: curated demo scenarios used for report results
- `scripts/`: helper scripts for Linux and PowerShell demo runs
- `scenarios_result/`: generated output logs from verified runs
- `lab_demo/`: images for generated output logs from verified lab runs

key functions in station.c and bus.c describe frame transmission, collision handling, carrier sensing, and forwarding logic.

## Build

On Linux:

```bash
make
```

If you do not want to use `make`:

```bash
gcc -Wall -Wextra -std=c11 -pedantic -o bus bus.c
gcc -Wall -Wextra -std=c11 -pedantic -o station station.c
```

## Run

Start the CBP first:

```bash
./bus 9000 bus.log
```
Or Run the bus in the background
```bash
./bus 9000 bus.log &
```
Then your shell prompt returns and you can start stations in the same terminal.

If you started it in the background and want to stop it:
pkill bus

Then start the execution of one station process per terminal or machine, 127.0.0.1 local IP is replaced with bus machine IP on lab computers:

```bash
./station 1 9101 127.0.0.1 9000 inputs/station1.txt station1.log
./station 2 9102 127.0.0.1 9000 inputs/station2.txt station2.log
./station 3 9103 127.0.0.1 9000 inputs/station3.txt station3.log
```

Or run the included Linux demo launcher:

```bash
chmod +x run_demo.sh
./run_demo.sh
```

Real Linux lab deployment:

1. Copy the compiled program files to each machine.
2. Run `bus` on one machine and note its IP address.
3. Run each `station` on any machine, replacing `127.0.0.1` with the CBP machine IP.
4. Give every station a unique local UDP port so the bus can reply correctly
5. ports 0–1023 are privileged/system while ports above 1024 are normal user ports. 

## Demo Scenarios

Verified scenarios are included for report submission:

- `scenarios/no_collision/`: one sender delivers a frame to a passive receiver without collision
- `scenarios/collision/`: two senders contend for the bus and BEBO resolves repeated collisions

- we created the results folders by running the two prepared demo scenarios:

```bash
./scripts/run_no_collision.sh
./scripts/run_collision_demo.sh
```

Linux permission helper:

```bash
chmod +x scripts/run_no_collision.sh scripts/run_collision_demo.sh
./scripts/run_no_collision.sh
./scripts/run_collision_demo.sh
```


## Input Format

Each station reads a private simulation file. Each line has the form:

```text
Frame <frame_number>, To Station <destination_station_number>
```

Example:

```text
Frame 1, To Station 3
Frame 2, To Station 4
```

## What Is Implemented

- Variable number of stations up to 10
- One shared bus process
- Two-part fixed-size frame simulation
- Collision detection at the CBP
- Collision notification back to involved stations
- Carrier-sense polling before transmission
- Binary exponential backoff (BEBO)
- Stop-after-16-collisions behavior
- Separate log file per process
- `select()`-based timed waiting so a process can react while waiting
- Post-send idle listening so stations can still receive frames after finishing their own input

## Notes About the Simulation

- A frame is modeled as two UDP messages with the same frame number.
- The bus stores only one in-flight frame at a time.
- Before a transmission attempt, a station asks the bus whether the channel is busy.
- Collisions are triggered when another station starts a frame during vulnerable windows:
  - before the second part arrives
  - before forwarding part 1
  - before forwarding part 2
- Time slot length is `100 ms`.
- Small internal delays (`PART_GAP_MS` and `TRANSFER_GAP_MS`) create the sending and uncertainty periods needed for collisions to appear during testing.
- For reproducible demos on one machine, stations briefly align to a shared start window before beginning transmission attempts.

## Example Output

Station logs include entries such as:

```text
Send part 1 of frame 1 to Station 3
Send part 2 of frame 1 to Station 3
A collision informed, wait for 1 time slot
```

Bus logs include entries such as:

```text
Receive part 1 of frame 1 from Station 1, to Station 3
Transfer part 1 of frame 1 from Station 1, to Station 3
Inform Station 1, Station 2, a collision
```
