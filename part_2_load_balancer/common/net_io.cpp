#include "net_io.hpp"
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
namespace netio {
bool write_all(int fd, const void* buf, size_t n) {
    const char* p = static_cast<const char*>(buf);
    size_t left = n;
    while (left > 0) {
        ssize_t w = ::send(fd, p, left, 0);
        if (w < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (w == 0) return false;
        left -= static_cast<size_t>(w);
        p    += w;
    }
    return true;
}
bool read_line(int fd, std::string& out_line) {
    out_line.clear();
    char c;
    while (true) {
        ssize_t r = ::recv(fd, &c, 1, 0);
        if (r < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (r == 0) {
            return !out_line.empty();
        }
        out_line.push_back(c);
        if (c == '\n') return true;
        if (out_line.size() > (1u<<20)) {
            return false;
        }
    }
}
static inline void normalize_to_lf(std::string& s) {
    if (s.size() >= 2 && s[s.size()-2] == '\r' && s.back() == '\n') {
        s.erase(s.end()-2);
        s.push_back('\n');
    }
}
bool read_n_lines(int fd, std::size_t n, std::vector<std::string>& lines, std::string& err) {
    lines.clear(); err.clear();
    lines.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        std::string line;
        if (!read_line(fd, line)) { err = "socket read error"; return false; }
        normalize_to_lf(line);
        lines.emplace_back(std::move(line));
    }
    return true;
}
bool send_lines_grouped(int fd, const std::vector<std::string>& lines,
                        std::size_t start_idx, std::size_t k, std::size_t group, std::string& err)
{
    err.clear();
    std::size_t end = start_idx + k;
    if (group == 0) group = 1;
    std::string buf;
    buf.reserve(4096);
    for (std::size_t i = start_idx; i < end; ) {
        buf.clear();
        std::size_t chunk = 0;
        for (; chunk < group && i < end; ++chunk, ++i) {
            if (lines[i].empty() || lines[i].back() != '\n') {
                buf.append(lines[i]).push_back('\n');
            } else {
                buf.append(lines[i]);
            }
        }
        if (!write_all(fd, buf.data(), buf.size())) {
            err = "socket write error";
            return false;
        }
    }
    return true;
}
}