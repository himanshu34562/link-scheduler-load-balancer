#include "backend_manager.hpp"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <cerrno>
#include <algorithm>
static int connect_with_timeout(const std::string& ip, int port, int timeout_ms) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    sockaddr_in addr{}; addr.sin_family = AF_INET; addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) { ::close(fd); return -1; }
    int res = ::connect(fd, (sockaddr*)&addr, sizeof(addr));
    if (res == 0) {
        fcntl(fd, F_SETFL, flags);
        return fd;
    }
    if (errno != EINPROGRESS) { ::close(fd); return -1; }
    fd_set wfds; FD_ZERO(&wfds); FD_SET(fd, &wfds);
    timeval tv{ timeout_ms/1000, (timeout_ms%1000)*1000 };
    res = ::select(fd+1, nullptr, &wfds, nullptr, &tv);
    if (res <= 0) { ::close(fd); return -1; }
    int err=0; socklen_t len=sizeof(err);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) < 0 || err!=0) { ::close(fd); return -1; }
    fcntl(fd, F_SETFL, flags);
    return fd;
}
BackendManager::BackendManager(const std::vector<std::pair<std::string,int>>& addrs) {
    backends_.reserve(addrs.size());
    for (auto& a: addrs) {
        BackendInfo info; info.ip=a.first; info.port=a.second;
        info.healthy=false; info.last_rtt_ms=1000; info.ok_count=0; info.fail_count=0; info.active_conns=0;
        backends_.push_back(std::move(info));
    }
}
std::optional<int> BackendManager::choose_weighted_rr() {
    int n = (int)backends_.size();
    if (n==0) return std::nullopt;
    std::vector<int> weights(n,0);
    int total=0;
    for (int i=0;i<n;i++) {
        if (!backends_[i].healthy) { weights[i]=0; continue; }
        int rtt = std::max(1, backends_[i].last_rtt_ms);
        int w = std::max(1, 1000 / rtt);
        weights[i] = w;
        total += w;
    }
    if (total==0) return std::nullopt;
    static thread_local std::vector<int> remaining;
    if ((int)remaining.size()!=n) remaining = weights;
    int start = rr_cursor_++;
    for (int tries=0; tries<n*2; ++tries) {
        int i = (start + tries) % n;
        if (weights[i]==0) continue;
        if (remaining[i] > 0) {
            remaining[i]--;
            return i;
        }
        bool all_zero=true;
        for (int k=0;k<n;k++) if (remaining[k]>0) { all_zero=false; break; }
        if (all_zero) { remaining = weights; remaining[i]--; return i; }
    }
    return std::nullopt;
}
std::optional<int> BackendManager::choose_least_connections() {
    int n=(int)backends_.size(); if (n==0) return std::nullopt;
    int best=-1; int best_score=INT32_MAX;
    for (int i=0;i<n;i++) {
        if (!backends_[i].healthy) continue;
        int score = backends_[i].active_conns * 1000 + backends_[i].last_rtt_ms;
        if (score < best_score) { best=i; best_score=score; }
    }
    if (best<0) return std::nullopt;
    return best;
}
std::pair<std::string,int> BackendManager::addr_of(int idx) const {
    return { backends_.at(idx).ip, backends_.at(idx).port };
}
int BackendManager::connect_backend(int idx, int timeout_ms) {
    auto [ip,port] = addr_of(idx);
    return connect_with_timeout(ip, port, timeout_ms);
}
void BackendManager::set_health(int idx, bool ok, int rtt_ms) {
    if (idx<0 || idx>=(int)backends_.size()) return;
    backends_[idx].healthy = ok;
    backends_[idx].last_rtt_ms = rtt_ms;
    if (ok) backends_[idx].ok_count++; else backends_[idx].fail_count++;
}
void BackendManager::inc_active(int idx){ backends_[idx].active_conns++; }
void BackendManager::dec_active(int idx){ backends_[idx].active_conns--; }