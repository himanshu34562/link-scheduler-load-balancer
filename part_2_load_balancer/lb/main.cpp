#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/poll.h>
#include <unistd.h>
#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>
#include <chrono>
#include <nlohmann/json.hpp>
#include "common/net_io.hpp"
#include "backend_manager.hpp"
#include "health_checker.hpp"
#include "proxy.hpp"
using json = nlohmann::json;
static std::atomic<bool> g_stop{false};
static int g_listen_fd = -1;
static void on_sigint(int) {
    g_stop = true;
    if (g_listen_fd >= 0) ::close(g_listen_fd);
}
struct LBConfig {
    std::string lb_ip = "127.0.0.1";
    int lb_port = 8000;
    struct Addr { std::string ip; int port; };
    std::vector<Addr> backends;
    std::string algo = "lc";
    std::string hc_log_file = "lb_health.log";
    int hc_interval_ms = 1000;
};
static bool load_config_json(LBConfig& cfg) {
    std::ifstream fin("config.json");
    if (!fin) {
        std::cerr << "lb: warning: config.json not found; will use defaults and ports 9001..9004 on 127.0.0.1\n";
        for (int i=0;i<4;++i) cfg.backends.push_back({"127.0.0.1", 9001+i});
        return true;
    }
    try {
        json j; fin >> j;
        if (j.contains("lb_ip"))   cfg.lb_ip   = j["lb_ip"].get<std::string>();
        if (j.contains("lb_port")) cfg.lb_port = j["lb_port"].get<int>();
        for (int i=1;i<=4;i++) {
            std::string ipk = "server"+std::to_string(i)+"_ip";
            std::string pk  = "server"+std::to_string(i)+"_port";
            if (j.contains(ipk) && j.contains(pk)) {
                cfg.backends.push_back({ j[ipk].get<std::string>(), j[pk].get<int>() });
            }
        }
        if (cfg.backends.empty()) {
            if (j.contains("server_ip") && j.contains("server_port")) {
                std::string ip = j["server_ip"].get<std::string>();
                int base = j["server_port"].get<int>();
                for (int i=0;i<4;++i) cfg.backends.push_back({ip, base + i});
            } else {
                for (int i=0;i<4;++i) cfg.backends.push_back({"127.0.0.1", 9001+i});
            }
        }
        if (j.contains("lb_algo")) cfg.algo = j["lb_algo"].get<std::string>();
        if (j.contains("lb_health_log")) cfg.hc_log_file = j["lb_health_log"].get<std::string>();
        if (j.contains("lb_hc_interval_ms")) cfg.hc_interval_ms = j["lb_hc_interval_ms"].get<int>();
    } catch (const std::exception& e) {
        std::cerr << "lb: config.json parse error: " << e.what() << "\n";
        return false;
    }
    return true;
}
static int create_listener(const std::string& ip, int port, int backlog=128) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return -1; }
    int yes = 1; setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
#ifdef SO_REUSEPORT
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &yes, sizeof(yes));
#endif
    sockaddr_in addr{}; addr.sin_family = AF_INET; addr.sin_port = htons(port);
    if (::inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
        std::cerr << "lb: invalid ip " << ip << "\n"; ::close(fd); return -1;
    }
    if (::bind(fd, (sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); ::close(fd); return -1; }
    if (::listen(fd, backlog) < 0) { perror("listen"); ::close(fd); return -1; }
    return fd;
}
int main(int argc, char** argv) {
    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, on_sigint);
    LBConfig cfg;
    for (int i=1;i<argc;i++) {
        std::string s = argv[i];
        auto need=[&]{ return i+1<argc; };
        if (s=="--algo" && need()) cfg.algo = argv[++i];
        else if (s=="--help") {
            std::cerr << "usage: lb [--algo wrr|lc]\n";
            return 0;
        }
    }
    if (!load_config_json(cfg)) return 1;
    std::cout << "lb: listening on " << cfg.lb_ip << ":" << cfg.lb_port
              << " backends=" << cfg.backends.size() << " algo=" << cfg.algo << "\n";
    std::vector<std::pair<std::string, int>> backends;
    for (const auto& s : cfg.backends) {
        backends.push_back(std::make_pair(s.ip, s.port));
    }
    BackendManager be_mgr(backends);
    HealthChecker hc(be_mgr, cfg.hc_log_file, cfg.hc_interval_ms);
    hc.start();
    g_listen_fd = create_listener(cfg.lb_ip, cfg.lb_port);
    if (g_listen_fd < 0) return 1;
    std::vector<std::thread> accept_threads;
    int accept_workers = 2;
    std::atomic<uint64_t> conn_id{0};
    auto accept_loop = [&]() {
        while (!g_stop.load()) {
            sockaddr_in cli{}; socklen_t cl = sizeof(cli);
            int cfd = ::accept(g_listen_fd, (sockaddr*)&cli, &cl);
            if (cfd < 0) {
                if (errno==EINTR && g_stop.load()) break;
                if (errno==EINTR) continue;
                perror("accept"); continue;
            }
            auto choice = (cfg.algo=="lc" ? be_mgr.choose_least_connections()
                                          : be_mgr.choose_weighted_rr());
            if (!choice) {
                std::cerr << "lb: no healthy backends; closing client\n";
                ::close(cfd); continue;
            }
            int idx = *choice;
            auto addr = be_mgr.addr_of(idx);
            std::thread([cfd, idx, addr, &be_mgr, id=conn_id.fetch_add(1)]() {
                auto start_time = std::chrono::steady_clock::now();
                int bfd = be_mgr.connect_backend(idx, 500);
                if (bfd < 0) { ::close(cfd); return; }
                be_mgr.inc_active(idx);
                auto start_ms = std::chrono::duration_cast<std::chrono::milliseconds>(start_time.time_since_epoch()).count();
                std::ofstream req_log("lb_requests.log", std::ios::app);
                if (req_log) {
                    req_log << "START conn_id=" << id << " backend=" << idx
                           << " addr=" << addr.first << ":" << addr.second
                           << " start_ms=" << start_ms << "\n";
                    req_log.flush();
                }
                proxy_bidirectional(cfd, bfd);
                ::close(cfd); ::close(bfd);
                be_mgr.dec_active(idx);
                auto end_time = std::chrono::steady_clock::now();
                auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();
                if (req_log) {
                    req_log << "END conn_id=" << id << " backend=" << idx
                           << " duration_ms=" << duration_ms << "\n";
                    req_log.flush();
                }
            }).detach();
        }
    };
    for (int i=0;i<accept_workers;i++)
        accept_threads.emplace_back(accept_loop);
    for (auto& t : accept_threads) t.join();
    hc.stop(); hc.join();
    if (g_listen_fd>=0) ::close(g_listen_fd);
    return 0;
}