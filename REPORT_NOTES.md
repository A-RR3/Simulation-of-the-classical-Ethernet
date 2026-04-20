# Project Report Notes

## Itemized Description

### Implemented

1. Communication Bus Process (`bus.c`)
   - Uses one UDP socket bound to a known port.
   - Maintains a table of registered stations and their socket addresses.
   - Buffers exactly one in-flight frame at a time to model the shared bus.
   - Detects collisions in the three main vulnerable windows required by the project.
   - Sends collision notifications to the stations involved.
   - Forwards frame part 1 and frame part 2 to the destination station when no collision occurs.

2. Station Process (`station.c`)
   - Reads its own simulation file line by line.
   - Uses carrier sense before each transmission attempt.
   - Sends each frame as two parts.
   - Waits between parts and after transmission using `select()` so collision notices can interrupt the flow.
   - Implements binary exponential backoff.
   - Stops retransmitting after 16 collisions.
   - Produces a separate activity log file.
   - Remains alive briefly after finishing its own input so it can still receive frames from other stations.

3. Interrupt-like behavior
   - Implemented with `select()` on UDP sockets rather than signals.
   - This allows a process to wait for a timeout while still reacting immediately to incoming messages.
   - This satisfies the project’s requirement that SP and CBP can be interrupted while waiting.

4. Logging
   - Every process writes timestamped messages to its own log file.
   - Logs show sends, receives, transfers, collisions, waiting times, and final success/failure.

### Not Fully Implemented

1. Exact physical propagation modeling
   - The program simulates contention windows with configurable short delays rather than modeling actual cable distance and bit-level propagation.

2. Reliability over lossy networks
   - The project uses UDP for simplicity and portability.
   - On a very lossy network, messages could be dropped by the transport layer.

## Main Design Choices

1. UDP instead of TCP
   - UDP keeps the design closer to packet-level communication.
   - It avoids connection management and works well for multiple machines.

2. `select()` for time slots and interrupts
   - `sleep()` is too coarse for the 100 ms slot time.
   - `select()` provides millisecond-scale waiting and lets the process react to incoming messages during a timeout.

3. Fixed-size frame messages
   - Each frame is represented as exactly two messages carrying the same frame number and endpoints.
   - This makes it easy for the CBP to identify frame parts that belong together.

4. Carrier sense
   - Before sending part 1, a station sends a small control request to the CBP to check if the bus is busy.
   - If the bus is busy, the station waits one slot and tries carrier sense again.

5. Demo synchronization
   - To make local demonstration runs reproducible, stations briefly align to a shared start window before their first transmission attempt.
   - This helps create repeatable collision scenarios for the report.

## Suggested Simulation Results To Include In The Final Report

1. A no-collision run with two or three stations.
2. A collision run where two stations start together and BEBO resolves the contention.
3. The exact input files used.
4. The generated `bus.log` and station log files as shown in the directory.
