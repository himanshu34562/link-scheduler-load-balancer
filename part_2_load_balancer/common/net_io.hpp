#pragma once
#include <cstddef>
#include <string>
#include <vector>
namespace netio {
bool write_all(int fd, const void* buf, size_t n);
bool read_line(int fd, std::string& out_line);
bool read_n_lines(int fd, std::size_t n, std::vector<std::string>& lines, std::string& err);
bool send_lines_grouped(int fd, const std::vector<std::string>& lines,
                        std::size_t start_idx, std::size_t k, std::size_t group, std::string& err);
inline bool recv_exact_lines(int fd, std::size_t n,
                             std::vector<std::string>& lines, std::string& err) {
    return read_n_lines(fd, n, lines, err);
}
inline bool send_lines(int fd, const std::vector<std::string>& lines,
                       std::size_t group, std::string& err) {
    return send_lines_grouped(fd, lines, 0, lines.size(), group, err);
}
}