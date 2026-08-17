# Link Scheduling — README (Basic)

This repo contains a minimal client/server for a link-scheduling assignment, implemented in **C++17** with **raw POSIX sockets** and a pluggable scheduler (**FCFS/SJF/RR**). It uses only the C++ standard library plus a single-header JSON library for simple config.

---

## 1) Directory Layout

```
.
├── CMakeLists.txt
├── config.json                 # optional runtime config
├── third_party/nlohmann/json.hpp  # single-header JSON
├── common/                     # shared protocol + socket helpers
├── server/                     # server acceptor, scheduler core, workers
├── client/                     # CLI client for PUT/GET
├── data/                       # created at runtime by the server (stored files)
└── server_metrics.csv          # per-request metrics (created at runtime)
```

---

## 2) Prerequisites

- Linux, `g++` with `-std=c++17`
- CMake ≥ 3.12
- **JSON header** (choose one):
  - **Vendored**: `third_party/nlohmann/json.hpp` (already in tree)
  - **System** (optional): `sudo apt-get install -y nlohmann-json3-dev`

---

## 3) Build

From the repo root:

```bash
mkdir -p build && cd build
cmake ..
cmake --build . -j
cd ..
```

Binaries produced:

```
build/server/server
build/client/client
```

---

## 4) Protocol (very short)

- **PUT**  
  Client → `PUT <filename> <N>\n` then sends exactly **N** lines.  
  Server saves to `data/<filename>`.

- **GET**  
  Client → `GET <filename>\n`  
  Server replies `OK <N>\n` (or `ERR <reason>\n`), then sends exactly **N** lines.

All lines end with `\n` (CRLF from input is normalized to `\n` internally).

---

## 5) Server Usage

```
server [--file config.json] --sched {fcfs|sjf|rr} [--quantum Q] --p N --workers N --port P
```

- `--sched`: scheduling policy (`fcfs`, `sjf`, `rr`)
- `--quantum Q`: **RR only**; time slice in ms (must be > 0 for RR)
- `--p N`: number of lines per work unit (packetization), N ≥ 1
- `--workers N`: worker threads count, N ≥ 1
- `--port P`: TCP port to listen on
- `--file config.json`: optional config file (see §7)

**Examples**
```bash
# RR
./build/server/server --sched rr --quantum 5 --p 4 --workers 2 --port 9000

# FCFS
./build/server/server --sched fcfs --p 3 --workers 4 --port 9000

# SJF
./build/server/server --sched sjf --p 8 --workers 4 --port 9000
```

> The server creates/uses a `data/` directory relative to where you run it.  
> Metrics (`server_metrics.csv`) are written in the server’s working directory.

---

## 6) Client Usage

```
client [--file config.json] --host H --port P --p N [--put local.txt | --get name --save out.txt]
```

- `--host H`, `--port P`: server address/port (overridden by config if provided)
- `--p N`: grouping for writes (PUT) and reads (GET) on the **client side**
- `--put local.txt`: upload local file (lines) → saved on server as `local.txt`
- `--get name --save out.txt`: download server file `name` → save to `out.txt`
- `--file config.json`: optional config file (see §7)

**Examples**
```bash
# PUT
./build/client/client --host 127.0.0.1 --port 9000 --p 4 --put local.txt

# GET
./build/client/client --host 127.0.0.1 --port 9000 --p 4 --get local.txt --save got.txt
diff -u local.txt got.txt   # should show no differences
```

---

## 7) Config File (`config.json`)

Optional JSON file to avoid typing host/port/threads repeatedly.

**Schema (keys used)**
```json
{
  "server_ip": "127.0.0.1",
  "server_port": 9000,
  "server_threads": 4,
  "client_threads": 8
}
```

- **Server** reads: `server_port`, `server_threads`
- **Client** reads: `server_ip`, `server_port`
- CLI flags always override config.

**Examples**
```bash
# Server using config for port/threads (RR & p via CLI)
./build/server/server --file config.json --sched rr --quantum 8 --p 5

# Client using config for host/port
./build/client/client --file config.json --p 5 --put local.txt
./build/client/client --file config.json --p 5 --get local.txt --save got.txt
```

---

## 8) Quick Experiment Recipes

Create test files:
```bash
printf "a
b
c
d
e
" > local.txt
yes "x" | head -n 2000 > big.txt
```

**Packetization effect**
```bash
# Server (RR)
./build/server/server --sched rr --quantum 5 --workers 2 --p 1 --port 9000

# Client p=1 (more send/recv)
./build/client/client --host 127.0.0.1 --port 9000 --p 1 --put big.txt
./build/client/client --host 127.0.0.1 --port 9000 --p 1 --get big.txt --save out1.txt
diff -u big.txt out1.txt

# Client p=50 (fewer calls)
./build/client/client --host 127.0.0.1 --port 9000 --p 50 --put big.txt
./build/client/client --host 127.0.0.1 --port 9000 --p 50 --get big.txt --save out2.txt
diff -u big.txt out2.txt
```

**Policy sweep**
```bash
# FCFS
./build/server/server --sched fcfs --workers 4 --p 5 --port 9000
# SJF
./build/server/server --sched sjf  --workers 4 --p 5 --port 9000
# RR
./build/server/server --sched rr   --workers 4 --p 5 --quantum 5 --port 9000
```

---

## 9) Metrics

`server_metrics.csv` is produced by the server with one row per request. Typical columns include:

```
req_id,op,fname,size_units,arrival_ms,start_ms,finish_ms,wait_ms,response_ms,policy,threads,p,quantum
```

- Times are relative (milliseconds since server start).
- `size_units` = number of p-line units the request consumed.
- `wait_ms = start_ms - arrival_ms`, `response_ms = finish_ms - arrival_ms`.

(Exact header may vary slightly depending on your local `scheduler_core.*`.)

---

## 10) Troubleshooting

- **“Is a directory”** → Run the binary, not the folder: `./build/server/server`, `./build/client/client`.
- **“Failed to read file”** → Run client from the directory that contains the file, or pass a correct path (e.g., `../big.txt`).
- **No file in `data/`** → The server writes under its own working directory. Start it from repo root to keep `./data/` alongside this README.
- **Broken pipe** → `SIGPIPE` is ignored in both mains (`signal(SIGPIPE, SIG_IGN)`).
- **Config not picked up** → Ensure `--file config.json` and keys match §7.
- **Port in use** → Change `--port` or stop the conflicting process.

---

## 11) Notes / Constraints

- C++17, `-pthread`, raw POSIX sockets only.
- No `bits/stdc++.h` (non-standard).
- Filenames allowed: `[A-Za-z0-9._-]` (no directories) — sanitized on both sides.
- Line-based content only (files treated as sequences of lines).

---

## 12) Clean Rebuild

```bash
rm -rf build
mkdir -p build && cd build
cmake ..
cmake --build . -j
cd ..
```
