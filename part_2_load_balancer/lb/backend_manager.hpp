#pragma once
#include <string>
#include <vector>
#include <optional>
#include <mutex>  // For synchronization instead of atomic
#include <chrono>
struct BackendInfo {
    std::string ip;
    int port;
    int active_conns{0};
    bool healthy{false};
    int last_rtt_ms{1000};
    uint64_t ok_count{0};
    uint64_t fail_count{0};
};
class BackendManager {
public:
    explicit BackendManager(const std::vector<std::pair<std::string, int>>& addrs);
    std::optional<int> choose_weighted_rr();
    std::optional<int> choose_least_connections();
    std::pair<std::string,int> addr_of(int idx) const;
    int connect_backend(int idx, int timeout_ms);
    void set_health(int idx, bool ok, int rtt_ms);
    void inc_active(int idx);
    void dec_active(int idx);
    size_t size() const { return backends_.size(); }
private:
    std::vector<BackendInfo> backends_;
    std::mutex mtx_;
    int rr_cursor_{0};
};