#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace netio {

// write all bytes (handles EINTR / short writes). returns false on error.
bool write_all(int fd, const void* buf, size_t n);

// read one line (includes trailing '\n'). returns false on error/EOF(without data).
bool read_line(int fd, std::string& out_line);

// read exactly n lines; normalizes line endings to '\n' (i.e., trims CRLF).
// Each returned string ends with a single '\n'.
// returns false on socket error or EOF before completing n lines.
bool read_n_lines(int fd, std::size_t n, std::vector<std::string>& lines, std::string& err);

// send k lines from lines[start_idx..), grouped in chunks of 'group' per write().
// group == p (packetization). returns false on error.
bool send_lines_grouped(int fd, const std::vector<std::string>& lines,
                        std::size_t start_idx, std::size_t k, std::size_t group, std::string& err);

// ---------- Convenience names to match the spec text ----------

// recv_exact_lines(fd, n) → same as read_n_lines
inline bool recv_exact_lines(int fd, std::size_t n,
                             std::vector<std::string>& lines, std::string& err) {
    return read_n_lines(fd, n, lines, err);
}

// send_lines(fd, vec, p) → send all vec, grouped by p lines per write()
inline bool send_lines(int fd, const std::vector<std::string>& lines,
                       std::size_t group, std::string& err) {
    return send_lines_grouped(fd, lines, /*start_idx=*/0, lines.size(), group, err);
}

} // namespace netio
