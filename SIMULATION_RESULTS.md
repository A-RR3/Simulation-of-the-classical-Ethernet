# Simulation Results

These results were generated from verified local runs on April 14, 2026 using the current codebase.

## Scenario 1: No Collision

Input files:

- `scenarios/no_collision/station1.txt`
- `scenarios/no_collision/station2.txt`
- `scenarios/no_collision/station3.txt`

Run command:

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\run_no_collision.ps1
```

Observed behavior:

- Station 1 sent frame 1 to Station 2.
- CBP received both parts and forwarded both parts.
- Station 2 received both parts successfully.
- No collision notices were generated.

Generated logs:

- `results/no_collision/bus.log`
- `results/no_collision/station1.log`
- `results/no_collision/station2.log`
- `results/no_collision/station3.log`

## Scenario 2: Collision and BEBO

Input files:

- `scenarios/collision/station1.txt`
- `scenarios/collision/station2.txt`
- `scenarios/collision/station3.txt`

Run command:

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\run_collision_demo.ps1
```

Observed behavior:

- Station 1 and Station 2 attempted to send to Station 3.
- The CBP detected repeated collisions when both stations started transmission during the vulnerable period.
- Both stations logged collision notices and random backoff waits.
- Station 2 eventually succeeded first.
- Station 1 retransmitted later and succeeded after additional backoff.
- Station 3 received both completed frames.

Generated logs:

- `results/collision/bus.log`
- `results/collision/station1.log`
- `results/collision/station2.log`
- `results/collision/station3.log`

## Suggested Report Attachment Set

Include these items in your submission:

- Source files: `bus.c`, `station.c`, `common.h`
- Build instructions: `README.md`
- Itemized implementation notes: `REPORT_NOTES.md`
- Input files under `scenarios/`
- Output logs under `results/`
- This summary file: `SIMULATION_RESULTS.md`
