#include "health_checker.hpp"
#include "common/net_io.hpp"
#include <chrono>
#include <fstream>
#include <vector>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
using Clock = std::chrono::steady_clock;
HealthChecker::HealthChecker(BackendManager& mgr, const std::string& log_file, int interval_ms)
: mgr_(mgr), log_file_(log_file), interval_ms_(interval_ms) {}
void HealthChecker::start() { th_ = std::thread(&HealthChecker::run, this); }
void HealthChecker::stop()  { stop_.store(true); }
void HealthChecker::join()  { if (th_.joinable()) th_.join(); }
void HealthChecker::run() {
    std::ofstream flog(log_file_, std::ios::app);
    if (!flog) {
        flog.clear();
    }
    int n = (int)mgr_.size();
    while (!stop_.load()) {
        for (int i=0;i<n;i++) {
            auto [ip,port] = mgr_.addr_of(i);
            int fd = mgr_.connect_backend(i, 200);
            bool ok=false; int rtt_ms=1000;
            auto t0 = Clock::now();
            if (fd >= 0) {
                const char* health_req = "GET /health_check HTTP/1.1\r\n\r\n";
                ::send(fd, health_req, strlen(health_req), 0);
                std::string line;
                if (netio::read_line(fd, line)) {
                    ok = (line.find("200 OK") != std::string::npos);
                }
                auto t1 = Clock::now();
                rtt_ms = (int)std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
                ::close(fd);
            }
            mgr_.set_health(i, ok, rtt_ms);
            if (flog) {
                flog << "ts_ms=" << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count()
                     << " backend=" << i << " ip=" << ip << " port=" << port
                     << " ok=" << (ok?1:0) << " rtt_ms=" << rtt_ms << "\n";
                flog.flush();
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms_));
    }
}