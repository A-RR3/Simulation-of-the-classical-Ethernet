# Final Project Report

## Title

Simulation of Classical Ethernet CSMA/CD Using C, Linux/UNIX Sockets, and a Client/Server Architecture

## 1. Introduction

This project implements a simulation of the classical Ethernet CSMA/CD protocol in the C programming language. The simulation models an Ethernet as a collection of independent processes communicating through sockets. Each station in the Ethernet is represented by one station process, and the shared communication medium is represented by a single Communication Bus Process (CBP).

The main objective of the project is to simulate the behavior of carrier sensing, collisions, collision notification, retransmission, and binary exponential backoff in a distributed process-based environment. The implementation follows the project requirements by reading frame transmission requests from per-station input files, transmitting frames in two parts, detecting collisions at the shared bus, and generating log files that describe the activities of both the stations and the bus.

## 2. System Structure

The simulated Ethernet consists of two types of processes:

1. Station Process (SP)
   Each station process represents one Ethernet station. A station reads its own simulation input file, sends frames to the CBP, reacts to collision notifications, performs binary exponential backoff, and records all major events in its own log file.

2. Communication Bus Process (CBP)
   The CBP simulates the common Ethernet bus. All station processes send their frame parts to the CBP. The CBP buffers one frame at a time, checks for collision conditions, forwards frame parts to destination stations when no collision occurs, and informs involved stations when a collision happens.

The implementation supports up to ten stations, which matches the practical project requirement given for the lab environment.

## 3. Communication Model

The project uses UDP sockets for all communication between processes. UDP was selected because it is simple, lightweight, and well suited for packet-style simulation. Each station communicates only with the CBP, and stations do not communicate directly with each other.

The bus process stores at most one in-flight frame at a time, detects collisions during the vulnerable transmission windows, and either forwards the frame parts to the destination station or informs the involved stations of a collision. Binary exponential backoff is implemented by choosing a random number of slot times after each collision, with one slot equal to 100 milliseconds.

The message exchange model is as follows:

1. A station starts and registers itself with the CBP.
2. Before attempting a transmission, the station performs carrier sense by asking the CBP whether the bus is busy.
3. If the bus is idle, the station sends part 1 of a frame.
4. If no collision is reported during the sending interval, the station sends part 2.
5. If no collision is reported during the uncertain period, the station assumes the frame has been delivered successfully.
6. The CBP forwards the two parts of the frame to the destination station when no collision occurs.
7. If a collision occurs, the CBP discards the affected transmission and informs the involved stations.

## 4. Frame Representation

For simplicity, all frames are treated as fixed-size logical units. Each frame is transmitted as two separate messages. These two messages together represent one frame and share the same frame number, source station number, and destination station number.

This design makes it possible to simulate the sending period and the uncertainty period required by the CSMA/CD protocol. It also allows the CBP to detect collisions in multiple vulnerable windows, which is one of the main requirements of the assignment.

## 5. Collision Detection

The CBP can hold only one in-flight frame at a time, which reflects the nature of a shared communication bus. A collision is detected when another station starts a new frame while the bus is still busy with the current frame. The program simulates the required collision situations:

1. Another station sends part 1 before the current sender sends part 2.
2. Another station sends part 1 after both parts have arrived at the CBP but before part 1 is forwarded.
3. Another station sends part 1 after the CBP forwards part 1 but before it forwards part 2.

Whenever one of these conditions occurs, the CBP discards the remaining frame data and sends collision messages to the involved stations.

## 6. Binary Exponential Backoff

After a collision, a station follows the binary exponential backoff algorithm. If the collision count is `i`, the station waits for a random number of slots from `0` to `2^i - 1` for `i <= 10`. After the tenth collision, the range is fixed at `0` to `1023` slots. After sixteen collisions, the station stops retransmitting and reports failure in its log.

In this project, one slot time is set to `100 ms`, matching the project specification. The waiting is implemented with `select()`-based timing instead of `sleep()` because `select()` gives better control for short waits and also allows the process to react to incoming messages while waiting.

## 7. Interrupt-Like Behavior

The project requires that both stations and the CBP be interruptible while waiting. This was implemented with `select()` on the socket descriptors.

In the station process, select() is used after sending part 1, after sending part 2, and during backoff-related waiting so that collision notifications can be received without blocking the program. In the bus process, select() is used before forwarding frame parts so that the arrival of another station’s frame can interrupt the current transmission and be treated as a collision.

This design has two important benefits:

1. A station can send part 1 and still immediately react if the CBP informs it of a collision.
2. The CBP can pause briefly before forwarding a frame part and still detect that another station has started transmitting.

This approach avoids the added complexity of using signals while still satisfying the intended interrupt behavior of the project.

## 8. Program Files

The final submission contains the following main files:

- `common.h`: shared message definitions, timing constants, logging helpers, and socket utility functions
- `bus.c`: implementation of the Communication Bus Process
- `station.c`: implementation of the Station Process
- `README.md`: build and execution instructions
- `REPORT_NOTES.md`: itemized implementation notes and design summary
- `SIMULATION_RESULTS.md`: summary of verified scenarios and generated outputs
- `scenarios/`: input files used for report demonstrations
- `results/`: log files produced by verified runs

## 9. Implemented Features

The following features were successfully implemented:

- Variable number of stations up to ten
- One central bus process
- Registration of stations with the CBP
- Carrier sense before transmission
- Frame transmission as two parts
- Collision detection at the bus
- Collision notification to the involved stations
- Binary exponential backoff
- Transmission termination after sixteen collisions
- Per-process log files
- Timer-based waiting with `select()`
- Verified no-collision and collision scenarios

## 10. Features Not Fully Implemented

The following aspects were simplified:

1. Exact physical propagation modeling
   The project simulates vulnerable timing windows using short delays instead of modeling actual cable distance, propagation speed, or bit-level Ethernet timing.

2. Reliable transport guarantees
   UDP was intentionally chosen for simplicity. On a lossy network, messages could theoretically be dropped by the transport layer.

These simplifications do not change the main educational goal of the project, which is to demonstrate CSMA/CD behavior, collision handling, and retransmission.

## 11. Simulation Input Format

Each station reads its own input file. Each line in the file has the form:

```text
Frame <frame_number>, To Station <destination_station_number>
```

Example:

```text
Frame 1, To Station 3
Frame 2, To Station 4
```

## 12. Compilation and Execution

On Linux, the program can be compiled with:

```bash
make
```

or

```bash
gcc -Wall -Wextra -std=c11 -pedantic -o bus bus.c
gcc -Wall -Wextra -std=c11 -pedantic -o station station.c
```

A typical execution sequence is:

```bash
./bus 9000 bus.log
./station 1 9101 127.0.0.1 9000 inputs/station1.txt station1.log
./station 2 9102 127.0.0.1 9000 inputs/station2.txt station2.log
./station 3 9103 127.0.0.1 9000 inputs/station3.txt station3.log
```

For the verified report demonstrations, helper scripts are also included under `scripts/`.

## 13. Simulation Results

Two report-ready scenarios were tested and verified.

### 13.1 No-Collision Scenario

In this scenario, Station 1 sends a frame to Station 2 while the bus is otherwise idle. The CBP receives both parts of the frame and forwards them successfully. Station 2 receives both parts, and no collision notification is generated.

This confirms that normal frame delivery works correctly when there is no contention on the bus.

### 13.2 Collision and BEBO Scenario

In this scenario, Station 1 and Station 2 both attempt to send a frame to Station 3. The CBP detects repeated collisions because both stations begin transmission during the vulnerable period. After each collision, the involved stations apply binary exponential backoff and retry later.

The verified logs show the expected behavior:

- both stations send part 1
- the CBP informs both stations of a collision
- both stations wait for random backoff times
- one station eventually succeeds first
- the other station retransmits later and also succeeds
- Station 3 receives both completed frames

This confirms that collision detection and BEBO retransmission are functioning correctly.

## 14. Logging

The program produces one log file for the CBP and one log file for each station. The logs include timestamped records of:

- frame sends
- frame receives
- frame transfers
- collision notifications
- backoff waiting periods
- successful deliveries
- failure after too many collisions

These logs form the main output of the simulation and provide evidence that the required protocol behavior is being followed.

## 15. Conclusion

This project successfully simulates the major behaviors of a classical Ethernet CSMA/CD network using C and socket programming. The final system includes a central bus process, multiple station processes, carrier sensing, collision detection, binary exponential backoff, and detailed event logging.

Although some real-world Ethernet timing details were simplified, the implementation captures the main protocol ideas required by the assignment and demonstrates them through verified input/output scenarios. The project is self-compilable, documented, and ready for testing with either the provided input files or new input data supplied by the instructor.
