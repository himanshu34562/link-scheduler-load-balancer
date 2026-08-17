#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace proto {

// ---- Protocol ----
// Client -> Server
//   PUT <filename> <lines>\n
//   <line 1>\n
//   ...
//   <line N>\n
//
//   GET <filename>\n
//
// Server -> Client (for GET)
//   OK <lines>\n
//   <line 1>\n
//   ...
//   <line N>\n
//
// Server -> Client (errors)
//   ERR <Reason>\n

enum class Op { PUT, GET, INVALID };

struct ParsedHeader {
    Op op = Op::INVALID;
    std::string filename;
    std::uint64_t lines = 0; // only for PUT
    std::string err;         // non-empty on parse error
};

// Strip CRLF to LF, trim trailing '\n'
void chomp(std::string& s);

// Very basic filename policy: allow [A-Za-z0-9._-] only
bool sanitize_filename(const std::string& in, std::string& out);

// Parse the first request line
// Examples:
//   "PUT foo.txt 120\n"
//   "GET bar.txt\n"
ParsedHeader parse_request_line(const std::string& line);

// Server response helpers
std::string make_ok_header(std::uint64_t lines);
std::string make_err(const std::string& why);

} // namespace proto
