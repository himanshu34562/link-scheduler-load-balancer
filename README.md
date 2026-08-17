# Multithreaded File-Transfer System with Load Balancing

A C++17 socket-based file transfer system with pluggable link-scheduling policies,
plus a load balancer that distributes client requests across multiple server
instances using health-check-driven algorithms.

## Structure

- `part_1_link_scheduling/` — Multithreaded PUT/GET file-transfer server with
  FCFS, SJF, and Round-Robin request scheduling. Includes per-request timing
  instrumentation (arrival/start/finish) and throughput/response-time experiments
  across server-thread count, client-thread count, and packetization size.
- `part_2_load_balancer/` — TCP load balancer sitting in front of 4 backend
  server instances. Implements Weighted Round-Robin (weighted by health-check
  RTT) and Least-Connections balancing algorithms, with 1-second health checks
  and comparative throughput experiments.

Each subfolder has its own README with build/run instructions and its own report
with experimental methodology and results.

## Stack

C++17, POSIX sockets, pthreads, JSON config-driven setup, Python for plotting.
