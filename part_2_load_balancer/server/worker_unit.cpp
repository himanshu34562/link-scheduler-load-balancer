#include "worker_unit.hpp"
#include "net_io.hpp"
#include "protocol.hpp"
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <mutex>
#include <chrono>
namespace linkio {
using lsched::Request;
static std::mutex g_csv_mu;
static std::ofstream& csv_file() {
    static std::ofstream ofs("server_metrics.csv", std::ios::out | std::ios::app);
    static bool header = false;
    if (ofs && !header) {
        ofs.seekp(0, std::ios::end);
        if (ofs.tellp() == 0) ofs << "arrival_ms,start_ms,finish_ms\n";
        header = true;
    }
    return ofs;
}
static inline long long to_ms(const lsched::Clock::time_point& tp) {
    using namespace std::chrono;
    return duration_cast<milliseconds>(tp.time_since_epoch()).count();
}
static void write_row(const lsched::Request& r) {
    std::lock_guard<std::mutex> lk(g_csv_mu);
    auto& f = csv_file();
    if (!f) return;
    f << to_ms(r.t_arrival) << "," << to_ms(r.t_start) << "," << to_ms(r.t_finish) << "\n";
    f.flush();
}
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
}
void on_finish(Request& r) {
    r.t_finish = lsched::Clock::now();
    write_row(r);
    auto* ctx = ctx_of(r);
    if (!ctx) return;
    if (ctx->fp_out) { ::fclose(ctx->fp_out); ctx->fp_out = nullptr; }
    if (ctx->sock_fd >= 0) { ::close(ctx->sock_fd); ctx->sock_fd = -1; }
    delete ctx;
    r.user_data = nullptr;
}
void on_start(Request& r) {
    if (!r.started) { r.t_start = lsched::Clock::now(); r.started = true; }
    auto* ctx = ctx_of(r);
    if (!ctx) return;
    ensure_data_dir();
    if (ctx->dir == Direction::PUT_IN) {
        ctx->dest_path = make_data_path(r.filename);
        ctx->fp_out = ::fopen(ctx->dest_path.c_str(), "wb");
        if (!ctx->fp_out) {
            ctx->total_lines = 0; ctx->lines_received = 0;
        }
    } else {
        ctx->src_path = make_data_path(r.filename);
        std::ifstream fin(ctx->src_path);
        if (!fin) {
            std::string err = proto::make_err("NotFound");
            netio::write_all(ctx->sock_fd, err.data(), err.size());
            r.remaining_units = 0;
            ctx->header_sent = true;
            return;
        }
        ctx->file_lines.clear();
        std::string line;
        while (std::getline(fin, line)) {
            line.push_back('\n');
            ctx->file_lines.emplace_back(std::move(line));
        }
        std::uint64_t total = ctx->file_lines.size();
        std::string ok = proto::make_ok_header(total);
        if (!netio::write_all(ctx->sock_fd, ok.data(), ok.size())) {
            r.remaining_units = 0;
            return;
        }
        ctx->header_sent = true;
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
    const std::uint64_t unit = (ctx->p_lines > 0 ? ctx->p_lines : 1);
    if (ctx->dir == Direction::PUT_IN) {
        if (!ctx->fp_out || ctx->total_lines == 0) {
            return false;
        }
        std::uint64_t need = unit;
        std::vector<std::string> lines;
        lines.reserve(need);
        std::uint64_t left = ctx->total_lines - ctx->lines_received;
        if (need > left) need = left;
        std::string err;
        if (!netio::read_n_lines(ctx->sock_fd, (std::size_t)need, lines, err)) {
            return false;
        }
        for (const auto& ln : lines) {
            size_t w = std::fwrite(ln.data(), 1, ln.size(), ctx->fp_out);
            if (w != ln.size()) return false;
        }
        ctx->lines_received += need;
        if (ctx->lines_received >= ctx->total_lines) {
            r.remaining_units = 0;
            return true;
        }
        if (r.remaining_units > 0) r.remaining_units--;
        return true;
    } else {
        if (!ctx->header_sent) {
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
}