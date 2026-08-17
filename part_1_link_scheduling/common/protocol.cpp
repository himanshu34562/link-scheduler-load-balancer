#include "protocol.hpp"
#include <sstream>
#include <cctype>

namespace proto {

void chomp(std::string& s) {
    if (!s.empty() && s.back() == '\n') s.pop_back();
    if (!s.empty() && s.back() == '\r') s.pop_back();
}

bool sanitize_filename(const std::string& in, std::string& out) {
    out.clear();
    if (in.empty()) return false;
    for (char c : in) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c=='.' || c=='_' || c=='-') {
            out.push_back(c);
        } else {
            return false;
        }
    }
    return !out.empty();
}

ParsedHeader parse_request_line(const std::string& line_in) {
    ParsedHeader ph;
    std::string line = line_in;
    // Remove trailing newline(s)
    std::string tmp = line;
    chomp(tmp);

    std::istringstream iss(tmp);
    std::string verb;
    if (!(iss >> verb)) { ph.err = "bad header"; return ph; }

    if (verb == "PUT") {
        std::string fname; unsigned long long n = 0;
        if (!(iss >> fname >> n)) { ph.err = "bad PUT header"; return ph; }
        std::string clean;
        if (!sanitize_filename(fname, clean)) { ph.err = "bad filename"; return ph; }
        ph.op = Op::PUT; ph.filename = clean; ph.lines = n;
    } else if (verb == "GET") {
        std::string fname;
        if (!(iss >> fname)) { ph.err = "bad GET header"; return ph; }
        std::string clean;
        if (!sanitize_filename(fname, clean)) { ph.err = "bad filename"; return ph; }
        ph.op = Op::GET; ph.filename = clean; ph.lines = 0;
    } else {
        ph.err = "unknown verb";
    }
    return ph;
}

std::string make_ok_header(std::uint64_t lines) {
    return "OK " + std::to_string(lines) + "\n";
}

std::string make_err(const std::string& why) {
    return "ERR " + why + "\n";
}

} // namespace proto
