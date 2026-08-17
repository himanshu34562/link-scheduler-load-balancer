#include "scheduler_core.hpp"
#include <random>

using namespace lsched;

static bool cpu_unit(Request& r) {
    // Simulate one atomic work unit without sleeping (deterministic CPU loop)
    volatile std::uint64_t acc = 0;
    for (int i = 0; i < 20000; ++i) acc += static_cast<std::uint64_t>(i);
    (void)acc;
    if (r.remaining_units > 0) r.remaining_units--;
    return true;
}

int main(int argc, char** argv) {
    // Args: policy workers quantum_ms
    Policy pol = Policy::RR;
    int workers = 4;
    int quantum = 5; // ms
    if (argc >= 2) {
        std::string s = argv[1];
        if (s == "fcfs") pol = Policy::FCFS;
        else if (s == "sjf") pol = Policy::SJF;
        else pol = Policy::RR;
    }
    if (argc >= 3) workers = std::max(1, std::atoi(argv[2]));
    if (argc >= 4) quantum = std::max(0, std::atoi(argv[3]));

    Metrics metrics("scheduler_metrics.csv");
    CoreConfig cfg{pol, workers, quantum, /*p_units=*/1};

    Callbacks cbs;
    cbs.on_start   = [](Request& r){ /* e.g., open file/socket if needed */ (void)r; };
    cbs.do_one_unit= cpu_unit;
    cbs.on_finish  = [](Request& r){ (void)r; };
    cbs.on_error   = [](Request& r, const std::string& why){
        std::cerr << "Req " << r.id << " error: " << why << "\n";
    };

    SchedulerCore core(cfg, metrics, cbs);
    core.start();

    // Submit some fake requests with mixed sizes
    std::mt19937 rng(123);
    std::uniform_int_distribution<int> dist(10, 120);
    const int NUM_REQ = 25;

    for (int i = 0; i < NUM_REQ; ++i) {
        auto r = std::make_shared<Request>();
        r->op = "SIM";
        r->filename = "req_" + std::to_string(i);
        r->total_units = static_cast<std::uint64_t>(dist(rng));
        r->remaining_units = r->total_units;
        r->est_cost = static_cast<double>(r->total_units); // for SJF
        r->t_arrival = Clock::now();
        core.submit(r);
    }

    // crude wait until all work drains (in production, track live count)
    std::this_thread::sleep_for(std::chrono::seconds(3));

    core.stop();
    core.join();

    std::cout << "Done. Metrics written to scheduler_metrics.csv\n";
    return 0;
}
