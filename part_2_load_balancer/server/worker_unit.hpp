#pragma once
#include "scheduler_core.hpp"  
#include <vector>
#include <string>
#include <memory>
#include <cstdio>
namespace linkio {
enum class Direction { PUT_IN, GET_OUT };
struct IOContext {
    Direction dir = Direction::PUT_IN;
    int sock_fd = -1;
    int p_lines = 1;
    std::uint64_t total_lines = 0;
    std::uint64_t lines_received = 0;
    std::string   dest_path;
    FILE*         fp_out = nullptr;
    std::string   src_path;
    std::vector<std::string> file_lines;
    std::uint64_t lines_sent = 0;
    bool header_sent = false;
};
std::string make_data_path(const std::string& filename);
void on_start(lsched::Request& r);
bool do_one_unit(lsched::Request& r);
void on_finish(lsched::Request& r);
void on_error(lsched::Request& r, const std::string& why);
}