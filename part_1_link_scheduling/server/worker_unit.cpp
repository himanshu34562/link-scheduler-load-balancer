#include "worker_unit.hpp"
#include "net_io.hpp"
#include "protocol.hpp"
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <fstream>

namespace linkio {

using lsched::Request;

static bool ensure_data_dir() {
    struct stat st{};
    if (::stat("data", &st) == 0) {
        return S_ISDIR(st.st_mode);
    }
    if (::mkdir("data", 0755) == 0) return true;
    return false;
}

std::string make_data_path(const std::string& filename) {
    return std::string("data/") + filename;
}

static IOContext* ctx_of(Request& r) {
    return reinterpret_cast<IOContext*>(r.user_data);
}

void on_error(Request& r, const std::string& why) {
    (void)why;
    // soft hook for logs if you like
}

void on_finish(Request& r) {
    auto* ctx = ctx_of(r);
    if (!ctx) return;

    // close file if any
    if (ctx->fp_out) { ::fclose(ctx->fp_out); ctx->fp_out = nullptr; }

    // always close the client socket at end of request
    if (ctx->sock_fd >= 0) { ::close(ctx->sock_fd); ctx->sock_fd = -1; }

    // free IOContext (we allocated with new at submit time)
    delete ctx;
    r.user_data = nullptr;
}

void on_start(Request& r) {
    auto* ctx = ctx_of(r);
    if (!ctx) return;

    ensure_data_dir();

    if (ctx->dir == Direction::PUT_IN) {
        // Open destination file for write (truncate or create)
        ctx->dest_path = make_data_path(r.filename);
        ctx->fp_out = ::fopen(ctx->dest_path.c_str(), "wb");
        if (!ctx->fp_out) {
            // Fatal error: cause do_one_unit to fail so request ends
            ctx->total_lines = 0; ctx->lines_received = 0;
        }
        // remaining_units already set by acceptor based on ceil(total_lines / p)
        // (Optionally you could send an ACK header here if your spec requires)
    } else { // GET_OUT
        ctx->src_path = make_data_path(r.filename);

        // Check file exists, preload lines to memory (simple & reliable)
        std::ifstream fin(ctx->src_path);
        if (!fin) {
            // send ERR immediately
            std::string err = proto::make_err("NotFound");
            netio::write_all(ctx->sock_fd, err.data(), err.size());
            // mark zero work so scheduler finishes
            r.remaining_units = 0;
            ctx->header_sent = true;
            return;
        }
        ctx->file_lines.clear();
        std::string line;
        while (std::getline(fin, line)) {
            line.push_back('\n'); // re-append newline
            ctx->file_lines.emplace_back(std::move(line));
        }
        std::uint64_t total = ctx->file_lines.size();
        // Send OK header with total lines once (before first unit)
        std::string ok = proto::make_ok_header(total);
        if (!netio::write_all(ctx->sock_fd, ok.data(), ok.size())) {
            r.remaining_units = 0; // will finish as error in do_one_unit
            return;
        }
        ctx->header_sent = true;

        // total_units/remaining_units should already reflect ceil(total/p)
        // but if acceptor couldn't precompute it, set it here:
        if (r.total_units == 0 && ctx->p_lines > 0) {
            r.total_units = (total + ctx->p_lines - 1) / ctx->p_lines;
            r.remaining_units = r.total_units;
        }
    }
}

bool do_one_unit(Request& r) {
    auto* ctx = ctx_of(r);
    if (!ctx) return false;
    if (r.remaining_units == 0) return true;

    // Number of lines to process in this unit
    const std::uint64_t unit = (ctx->p_lines > 0 ? ctx->p_lines : 1);

    if (ctx->dir == Direction::PUT_IN) {
        if (!ctx->fp_out || ctx->total_lines == 0) {
            // open failed or zero-sized PUT — treat as error
            return false;
        }
        // Read up to 'unit' lines from socket
        std::uint64_t need = unit;
        std::vector<std::string> lines;
        lines.reserve(need);

        // But never exceed total_lines
        std::uint64_t left = ctx->total_lines - ctx->lines_received;
        if (need > left) need = left;

        std::string err;
        if (!netio::read_n_lines(ctx->sock_fd, (std::size_t)need, lines, err)) {
            return false;
        }
        // Write to file as-is
        for (const auto& ln : lines) {
            size_t w = std::fwrite(ln.data(), 1, ln.size(), ctx->fp_out);
            if (w != ln.size()) return false;
        }
        ctx->lines_received += need;

        // If we received all lines for the PUT, we’re done
        if (ctx->lines_received >= ctx->total_lines) {
            r.remaining_units = 0;
            return true;
        }
        // Otherwise: consume one scheduling unit and decrement remaining_units
        if (r.remaining_units > 0) r.remaining_units--;
        return true;

    } else { // GET_OUT
        if (!ctx->header_sent) {
            // on_start should have sent it
            return false;
        }
        std::uint64_t total = ctx->file_lines.size();
        if (ctx->lines_sent >= total) {
            r.remaining_units = 0;
            return true;
        }
        std::uint64_t left = total - ctx->lines_sent;
        std::uint64_t k = unit;
        if (k > left) k = left;

        std::string err;
        if (!netio::send_lines_grouped(ctx->sock_fd, ctx->file_lines,
                                       (std::size_t)ctx->lines_sent,
                                       (std::size_t)k,
                                       (std::size_t)ctx->p_lines,
                                       err)) {
            return false;
        }
        ctx->lines_sent += k;

        if (ctx->lines_sent >= total) {
            r.remaining_units = 0;
            return true;
        }
        if (r.remaining_units > 0) r.remaining_units--;
        return true;
    }
}

} // namespace linkio
