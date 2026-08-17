# Multithreaded File-Transfer System with Link Scheduling & Load Balancing

A C++17 systems project built around a custom PUT/GET file-transfer protocol over
raw POSIX sockets. It has two parts that build on each other:

1. A **multithreaded file server** with pluggable request-scheduling policies
   and per-request timing instrumentation.
2. A **TCP load balancer** that sits in front of multiple server instances and
   distributes traffic using health-check-driven algorithms.

Both parts share a common protocol layer, so the load balancer is a drop-in
front end for the servers built in Part 1.

---

## Part 1 — Link Scheduling Server (`part_1_link_scheduling/`)

A multithreaded server that accepts concurrent client connections and serves
`PUT`/`GET` file-transfer requests, with the request queue governed by a
selectable scheduling policy.

**Features**
- Thread pool of worker threads, sized via `config.json`
- Three scheduling policies, selected at launch:
  - `fcfs` — First-Come-First-Served
  - `sjf` — Shortest-Job-First
  - `rr` — Round-Robin (configurable time quantum)
- Per-request timestamping on a monotonic clock: **arrival**, **service start**,
  **finish** — used to derive waiting time and response time
- Configurable packetization (`--p`): controls how many lines of a file are
  batched per `send()` call, used to study its effect on throughput
- JSON-driven configuration for network and concurrency parameters

**Build**
```bash
cd part_1_link_scheduling
mkdir build && cd build
cmake ..
make
```

**Run**
```bash
# Server
./build/server/server --sched rr --quantum 5 --file data/big.txt --p 4

# Client (separate terminal)
./build/client/client
```

Swap `--sched rr --quantum 5` for `--sched fcfs` or `--sched sjf` to test other
policies. See `config.json` for network/thread settings.

**Experiments**

Located in `scripts/`, `results/`, and `graphs/` — sweeps across:
- Server thread count (fixed client load)
- Client thread count (fixed server threads)
- Packetization size (`--p`)
- All three scheduling policies, compared on mean/median response time,
  waiting time, and throughput (req/s)

Full methodology and analysis in the included report.

---

## Part 2 — Load Balancer (`part_2_load_balancer/`)

A concurrent TCP load balancer that exposes the same PUT/GET client-facing API
as a single server, while forwarding requests to four independent backend
instances (each an instance of the Part 1 server).

**Features**
- Accepts client connections and forwards to one of 4 backend servers,
  transparently to the client
- Background health checker: pings each backend once per second, logs
  round-trip time and up/down status
- Two distinct load-balancing algorithms, both driven by live health-check data:
  - **Weighted Round-Robin** — backend weight derived from observed health-check RTT
  - **Least Connections** — routes to the backend with the fewest active connections
- Per-backend request/response logging for traffic analysis

**Build**
```bash
cd part_2_load_balancer
mkdir build && cd build
cmake ..
make
```

**Run**

Requires 4 backend servers (ports set in `config.json`) plus the load balancer:
```bash
# Terminals 1–4: one backend server per config.json entry (ports 9001–9004)
./build/server/server --sched fcfs --file ../data/big.txt --p 4

# Terminal 5: load balancer
./build/lb/lb

# Terminal 6+: client(s), talking to the LB's port (8000) instead of a backend directly
./build/client/client
```

**Experiments**

`experiment_results/` contains health-check logs and per-request metrics for
both algorithms across varying client-thread counts (1/2/4/8), with comparison
plots in `plots/` (`algorithm_comparison.png`, `scaling_comparison.png`).

---

## Stack

C++17 · POSIX sockets · pthreads · CMake · nlohmann/json · Python (matplotlib,
for experiment plotting)

## Repo layout

```
part_1_link_scheduling/   # multithreaded scheduling server
part_2_load_balancer/     # load balancer + 4-backend deployment
```

Each subfolder has its own README with detailed build/run instructions, and a
PDF report describing implementation, experimental setup, and results.