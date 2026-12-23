# SWYNEX Task 3: Implement capacity allocation (C++)

Simulated logistics allocation project, built on Task 2.

## Run
    g++ -std=c++17 src/main.cpp -o shipments
    ./shipments data/practice-data.csv data/synthetic-fleet.csv output/allocation.csv

## Workflow
Input CSV -> validation (Task 1) -> priority queue (Task 2) -> capacity allocation -> `output/allocation.csv`.
Input files are never modified.

## Allocation rules
- Shipments are taken high, medium, low; FIFO within the same priority
- A shipment goes to the first vehicle of its zone with enough remaining capacity
- Otherwise it is reported as UNALLOCATED with a reason
- A lower priority shipment may still be allocated if it fits in the space left

## Assumptions
- The supplied data does not identify vehicles, so `data/synthetic-fleet.csv` is SYNTHETIC: one 50 kg vehicle per zone (A, B, C)
- The row field `vehicle_capacity` is used only as a per-shipment check (weight must not exceed it), not as fleet capacity
- weight and capacity are in kg; priority is low, medium or high
- Missing values are rejected, never filled in

## Validation
`evidence/validation-results.csv` with logs. T01 uses the supplied practice data; T02 to T04 use synthetic shipments.

## Limitations
- Greedy method: does not search for the best total load
- One trip per vehicle
- No quoted commas in CSV
