#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace lsched {

using Clock = std::chrono::steady_clock;
using Ms    = std::chrono::milliseconds;

enum class Policy { FCFS, SJF, RR };

struct Request {
    // Identity & bookkeeping
    std::uint64_t id = 0;

    // (Optional) fields you’ll likely fill when wiring from the server:
    int fd = -1;                      // socket (if relevant)
    std::string op;                   // "GET" / "PUT" (optional)
    std::string filename;             // optional

    // “Size/cost” modeling
    std::uint64_t total_units = 0;    // total work units (e.g., total packets/“p lines”)
    std::uint64_t remaining_units = 0;// decremented by your do_one_unit callback
    double        est_cost = 0.0;     // for SJF priority (can be remaining or predicted)

    // Timestamps (monotonic)
    Clock::time_point t_arrival{};
    Clock::time_point t_start{};
    Clock::time_point t_finish{};

    // State flags
    bool started = false;
    bool error   = false;

    // Arbitrary per-request scratch space for your callback (optional)
    void* user_data = nullptr;
};

struct Callbacks {
    // Called the very first time a worker starts serving the request
    std::function<void(Request&)> on_start = nullptr;

    // Must perform exactly ONE “work unit”. Return:
    //  - true  : unit succeeded (remaining_units should be decremented by you)
    //  - false : unrecoverable error (core will mark error and finish)
    std::function<bool(Request&)> do_one_unit = nullptr;

    // Called when request finishes (either success or error)
    std::function<void(Request&)> on_finish = nullptr;

    // Optional error hook for logging
    std::function<void(Request&, const std::string&)> on_error = nullptr;
};

struct MetricsRow {
    std::uint64_t id;
    std::string   op;
    std::string   fname;
    std::uint64_t size_units;
    long long     arrival_ms;
    long long     start_ms;
    long long     finish_ms;
    long long     wait_ms;
    long long     response_ms;
    std::string   policy;
    int           workers;
    int           quantum_ms;
    int           p_units; // your packetization (if you pass it through)
    bool          error;
};

class Metrics {
public:
    explicit Metrics(const std::string& csv_path)
        : csv_path_(csv_path) {
        // write header immediately
        std::lock_guard<std::mutex> lk(m_);
        std::ofstream f(csv_path_, std::ios::out);
        f << "req_id,op,filename,size_units,arrival_ms,start_ms,finish_ms,wait_ms,response_ms,"
             "policy,workers,quantum_ms,p_units,error\n";
    }

    void add(const MetricsRow& row) {
        std::lock_guard<std::mutex> lk(m_);
        std::ofstream f(csv_path_, std::ios::app);
        f << row.id << ','
          << row.op << ','
          << row.fname << ','
          << row.size_units << ','
          << row.arrival_ms << ','
          << row.start_ms << ','
          << row.finish_ms << ','
          << row.wait_ms << ','
          << row.response_ms << ','
          << row.policy << ','
          << row.workers << ','
          << row.quantum_ms << ','
          << row.p_units << ','
          << (row.error ? 1 : 0) << "\n";
    }

private:
    std::string csv_path_;
    std::mutex  m_;
};

class ReadyQueue {
public:
    explicit ReadyQueue(Policy p) : policy_(p) {}

    void push(const std::shared_ptr<Request>& r) {
        std::lock_guard<std::mutex> lk(m_);
        if (policy_ == Policy::SJF) {
            pq_.push(r);
        } else {
            dq_.push_back(r);
        }
        cv_.notify_one();
    }

    // Pop blocks until: item available OR stop requested (and empty).
    std::shared_ptr<Request> pop() {
        std::unique_lock<std::mutex> lk(m_);
        cv_.wait(lk, [&]{
            return stop_ || (!dq_.empty()) || (!pq_.empty());
        });
        if (stop_ && dq_.empty() && pq_.empty()) {
            return nullptr;
        }
        if (policy_ == Policy::SJF) {
            auto r = pq_.top();
            pq_.pop();
            return r;
        }
        auto r = dq_.front();
        dq_.pop_front();
        return r;
    }

    // Requeue: used only for RR (and can be OK for FCFS if you explicitly want it).
    void requeue(const std::shared_ptr<Request>& r) {
        std::lock_guard<std::mutex> lk(m_);
        if (policy_ == Policy::SJF) {
            // Non-preemptive SJF by design. If you ever need preemption, push by updated est_cost.
            pq_.push(r);
        } else {
            dq_.push_back(r);
        }
        cv_.notify_one();
    }

    void stop() {
        std::lock_guard<std::mutex> lk(m_);
        stop_ = true;
        cv_.notify_all();
    }

private:
    struct SjfCmp {
        bool operator()(const std::shared_ptr<Request>& a,
                        const std::shared_ptr<Request>& b) const {
            // smaller est_cost first; tie-breaker = earlier arrival (lower id)
            if (a->est_cost == b->est_cost)
                return a->id > b->id;
            return a->est_cost > b->est_cost;
        }
    };

    Policy policy_;
    std::deque<std::shared_ptr<Request>> dq_;
    std::priority_queue<
        std::shared_ptr<Request>,
        std::vector<std::shared_ptr<Request>>,
        SjfCmp
    > pq_;

    std::mutex              m_;
    std::condition_variable cv_;
    bool                    stop_ = false;
};

struct CoreConfig {
    Policy policy = Policy::FCFS;
    int    workers = 4;
    int    quantum_ms = 0;    // required for RR
    int    p_units = 1;       // for metrics (your packetization knob)
};

class SchedulerCore {
public:
    SchedulerCore(const CoreConfig& cfg,
                  Metrics& metrics,
                  Callbacks cbs)
    : cfg_(cfg), rq_(cfg.policy), metrics_(metrics), cbs_(std::move(cbs)) {}

    ~SchedulerCore() { stop(); join(); }

    // Assign an ID & arrival timestamp if not already set.
    void submit(const std::shared_ptr<Request>& r) {
        if (r->id == 0) r->id = next_id_.fetch_add(1, std::memory_order_relaxed);
        if (r->t_arrival == Clock::time_point{}) r->t_arrival = Clock::now();
        if (cfg_.policy == Policy::SJF && r->est_cost <= 0.0) {
            // default SJF key to remaining units if caller didn't set
            r->est_cost = static_cast<double>(r->remaining_units);
        }
        rq_.push(r);
    }

    void start() {
        std::lock_guard<std::mutex> lk(pool_m_);
        if (!workers_.empty()) return;
        stop_flag_ = false;
        for (int i = 0; i < cfg_.workers; ++i) {
            workers_.emplace_back(&SchedulerCore::worker_loop, this, i);
        }
    }

    void stop() {
        stop_flag_ = true;
        rq_.stop();
    }

    void join() {
        std::lock_guard<std::mutex> lk(pool_m_);
        for (auto& t : workers_) if (t.joinable()) t.join();
        workers_.clear();
    }

private:
    static long long to_ms(const Clock::time_point& t0, const Clock::time_point& t) {
        return std::chrono::duration_cast<Ms>(t - t0).count();
    }

    void record_metrics(Request& r) {
        const auto base = start_time_;
        MetricsRow row;
        row.id          = r.id;
        row.op          = r.op;
        row.fname       = r.filename;
        row.size_units  = r.total_units;
        row.arrival_ms  = to_ms(base, r.t_arrival);
        row.start_ms    = to_ms(base, r.t_start);
        row.finish_ms   = to_ms(base, r.t_finish);
        row.wait_ms     = row.start_ms - row.arrival_ms;
        row.response_ms = row.finish_ms - row.arrival_ms;
        row.policy      = (cfg_.policy == Policy::FCFS ? "fcfs" :
                           cfg_.policy == Policy::SJF  ? "sjf"  : "rr");
        row.workers     = cfg_.workers;
        row.quantum_ms  = cfg_.quantum_ms;
        row.p_units     = cfg_.p_units;
        row.error       = r.error;
        metrics_.add(row);
    }

    void worker_loop(int wid) {
        while (!stop_flag_) {
            auto req = rq_.pop();
            if (!req) break; // stopping and empty

            if (!req->started) {
                req->started = true;
                req->t_start = Clock::now();
                if (cbs_.on_start) cbs_.on_start(*req);
            }

            auto slice_start = Clock::now();

            // Serve until done (or RR quantum expires, or error)
            for (;;) {
                // Try one unit
                bool ok = true;
                if (cbs_.do_one_unit) {
                    ok = cbs_.do_one_unit(*req);
                } else {
                    // If no callback is provided, treat as error to avoid infinite loop
                    ok = false;
                }

                if (!ok) {
                    req->error = true;
                    req->t_finish = Clock::now();
                    if (cbs_.on_error) cbs_.on_error(*req, "do_one_unit returned false");
                    if (cbs_.on_finish) cbs_.on_finish(*req);
                    record_metrics(*req);
                    break;
                }

                if (req->remaining_units == 0) {
                    req->t_finish = Clock::now();
                    if (cbs_.on_finish) cbs_.on_finish(*req);
                    record_metrics(*req);
                    break;
                }

                // RR preemption check (after 1 unit)
                if (cfg_.policy == Policy::RR && cfg_.quantum_ms > 0) {
                    auto elapsed = std::chrono::duration_cast<Ms>(Clock::now() - slice_start).count();
                    if (elapsed >= cfg_.quantum_ms) {
                        // yield fairly: put back at tail
                        rq_.requeue(req);
                        // move on to next request
                        break;
                    }
                }

                // FCFS/SJF continue until completion (non-preemptive)
                if (cfg_.policy != Policy::RR) {
                    continue;
                }
            }
        }
    }

private:
    CoreConfig           cfg_;
    ReadyQueue           rq_;
    Metrics&             metrics_;
    Callbacks            cbs_;
    std::atomic<bool>    stop_flag_{false};
    std::vector<std::thread> workers_;
    std::mutex           pool_m_;
    std::atomic<std::uint64_t> next_id_{1};
    const Clock::time_point start_time_ = Clock::now();
};

} // namespace lsched
