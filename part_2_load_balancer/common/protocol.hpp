#pragma once
#include <string>
#include <vector>
#include <cstdint>
namespace proto {
enum class Op { PUT, GET, INVALID };
struct ParsedHeader {
    Op op = Op::INVALID;
    std::string filename;
    std::uint64_t lines = 0;
    std::string err;
};
void chomp(std::string& s);
bool sanitize_filename(const std::string& in, std::string& out);
ParsedHeader parse_request_line(const std::string& line);
std::string make_ok_header(std::uint64_t lines);
std::string make_err(const std::string& why);
}