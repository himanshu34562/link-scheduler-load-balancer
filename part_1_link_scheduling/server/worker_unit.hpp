#pragma once
#include "scheduler_core.hpp"   // from my earlier scheduler core
#include <vector>
#include <string>
#include <memory>
#include <cstdio>

// Glue layer between scheduler and protocol/file semantics
namespace linkio {

// Direction of transfer for a request
enum class Direction { PUT_IN, GET_OUT };

// Per-request I/O context that lives in Request::user_data
struct IOContext {
    Direction dir = Direction::PUT_IN;
    int sock_fd = -1;

    // Packetization: number of text lines per "work unit"
    int p_lines = 1;

    // ---- PUT state ----
    // total lines to receive (from header)
    std::uint64_t total_lines = 0;
    std::uint64_t lines_received = 0;
    std::string   dest_path;  // e.g., data/<filename>
    FILE*         fp_out = nullptr;

    // ---- GET state ----
    std::string   src_path;   // e.g., data/<filename>
    std::vector<std::string> file_lines;       // preloaded file lines (each ends with '\n')
    std::uint64_t lines_sent = 0;

    // Whether we already sent/received the GET/PUT response header
    bool header_sent = false;
};

// Create "data/<filename>" path
std::string make_data_path(const std::string& filename);

// on_start: open files / preload, send GET OK header, etc.
void on_start(lsched::Request& r);

// do_one_unit: transfer exactly p_lines (or fewer if finishing). Returns false on hard error.
bool do_one_unit(lsched::Request& r);

// on_finish: close files; best-effort cleanup.
void on_finish(lsched::Request& r);

// on_error: (optional) log
void on_error(lsched::Request& r, const std::string& why);

} // namespace linkio
