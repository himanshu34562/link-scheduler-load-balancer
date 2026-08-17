#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
#include <atomic>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <nlohmann/json.hpp>
#include "protocol.hpp"
#include "net_io.hpp"
#include "worker_unit.hpp"
#include "scheduler_core.hpp"
using json = nlohmann::json;
using namespace std;
struct ServerArgs {
    int port = 9000;
    int workers = 4;
    string sched = "rr";
    int quantum_ms = 5;
    int p_lines = 4;
    string dataset_path;
};
static void usage() {
    cerr <<
      "usage: server --sched {fcfs|sjf|rr} [--quantum Q] --file PATH --p N [--port P] [--workers W]\n"
      "notes:\n"
      "  - workers and port can be set via CLI args or read from config.json (server_threads, server_port)\n"
      "  - rr requires --quantum > 0; p >= 1; --file is required\n";
}
static bool parse_cli(int argc, char** argv, ServerArgs& a) {
    for (int i=1; i<argc; ++i) {
        string s = argv[i]; auto need=[&]{ return i+1<argc; };
        if      (s=="--sched"   && need()) a.sched = argv[++i];
        else if (s=="--quantum" && need()) a.quantum_ms = atoi(argv[++i]);
        else if (s=="--file"    && need()) a.dataset_path = argv[++i];
        else if (s=="--p"       && need()) a.p_lines = atoi(argv[++i]);
        else if (s=="--port"    && need()) a.port = atoi(argv[++i]);
        else if (s=="--workers" && need()) a.workers = atoi(argv[++i]);
        else if (s=="--help") { usage(); return false; }
        else { cerr<<"unknown option: "<<s<<"\n"; usage(); return false; }
    }
    return true;
}
static void load_config_json(ServerArgs& a) {
    ifstream fin("config.json");
    if (!fin) {
        cerr << "warning: config.json not found; using defaults port=9000, workers=4\n";
        return;
    }
    try {
        json j; fin >> j;
        if (j.contains("server_port")    && j["server_port"].is_number_integer())
            a.port = j["server_port"].get<int>();
        if (j.contains("server_threads") && j["server_threads"].is_number_integer())
            a.workers = j["server_threads"].get<int>();
    } catch (const std::exception& e) {
        cerr << "config.json parse error: " << e.what() << "\n";
    }
}
static void handle_health_check(int client_socket) {
    const char* health_response = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\nServer is healthy!";
    send(client_socket, health_response, strlen(health_response), 0);
}
static std::atomic<bool> g_stop{false};
static int g_listen_fd = -1;
static void on_sigint(int){ g_stop = true; if (g_listen_fd>=0) ::close(g_listen_fd); }
static lsched::Policy to_policy(const string& s) {
    if (s=="fcfs") return lsched::Policy::FCFS;
    if (s=="sjf")  return lsched::Policy::SJF;
    return lsched::Policy::RR;
}
static void submit_socket(int cfd, int p_lines, lsched::SchedulerCore& core) {
    using namespace lsched;
    string line;
    if (!netio::read_line(cfd, line)) {
        auto err = proto::make_err("bad header"); netio::write_all(cfd, err.data(), err.size());
        ::close(cfd); return;
    }
    auto ph = proto::parse_request_line(line);
    if (!ph.err.empty() || ph.op==proto::Op::INVALID) {
        auto err = proto::make_err(ph.err.empty()?"bad header":ph.err); netio::write_all(cfd, err.data(), err.size());
        ::close(cfd); return;
    }
    auto req = std::make_shared<lsched::Request>();
    req->op = (ph.op==proto::Op::PUT ? "PUT" : "GET");
    req->filename = ph.filename;
    req->t_arrival = lsched::Clock::now();
    auto* ctx = new linkio::IOContext();
    ctx->sock_fd = cfd; ctx->p_lines = p_lines;
    if (ph.op==proto::Op::PUT) {
        ctx->dir = linkio::Direction::PUT_IN;
        ctx->total_lines = ph.lines;
        req->total_units     = (ph.lines + p_lines - 1) / p_lines;
        req->remaining_units = req->total_units;
        req->est_cost        = static_cast<double>(req->remaining_units);
    } else {
        ctx->dir = linkio::Direction::GET_OUT;
        req->total_units     = 0;
        req->remaining_units = 0;
        req->est_cost        = 1.0;
    }
    req->user_data = ctx;
    core.submit(req);
}
int main(int argc, char** argv) {
    signal(SIGPIPE, SIG_IGN);
    ServerArgs args;
    if (!parse_cli(argc, argv, args)) return 1;
    load_config_json(args);
    if (args.sched!="fcfs" && args.sched!="sjf" && args.sched!="rr") {
        cerr<<"error: --sched must be fcfs|sjf|rr\n"; usage(); return 1;
    }
    if (args.sched=="rr" && args.quantum_ms<=0) {
        cerr<<"error: rr requires --quantum > 0\n"; usage(); return 1;
    }
    if (args.p_lines<=0) { cerr<<"error: --p must be >= 1\n"; usage(); return 1; }
    if (args.dataset_path.empty()) { cerr<<"error: --file <path> is required\n"; usage(); return 1; }
    if (args.workers<=0) { cerr<<"config.json: server_threads must be >= 1\n"; return 1; }
    if (args.port<=0 || args.port>65535) { cerr<<"config.json: server_port invalid\n"; return 1; }
    lsched::CoreConfig cfg;
    cfg.policy     = to_policy(args.sched);
    cfg.workers    = args.workers;
    cfg.quantum_ms = args.quantum_ms;
    cfg.p_units    = args.p_lines;
    lsched::Metrics metrics("server_metrics.csv");
    lsched::Callbacks cbs;
    cbs.on_start    = linkio::on_start;
    cbs.do_one_unit = linkio::do_one_unit;
    cbs.on_finish   = linkio::on_finish;
    cbs.on_error    = linkio::on_error;
    lsched::SchedulerCore core(cfg, metrics, cbs);
    core.start();
    int lf = ::socket(AF_INET, SOCK_STREAM, 0);
    if (lf<0){ perror("socket"); return 1; }
    g_listen_fd = lf;
    int yes=1; setsockopt(lf,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
    sockaddr_in addr{}; addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_ANY);
    addr.sin_port=htons(args.port);
    if (::bind(lf,(sockaddr*)&addr,sizeof(addr))<0){ perror("bind"); ::close(lf); return 1; }
    if (::listen(lf,128)<0){ perror("listen"); ::close(lf); return 1; }
    cerr << "Server: port="<<args.port
         << " sched="<<args.sched
         << " workers="<<args.workers
         << " p="<<args.p_lines
         << (args.sched=="rr" ? (" quantum="+to_string(args.quantum_ms)) : "")
         << " dataset="<<args.dataset_path
         << " (workers/port from config.json)\n";
    while(!g_stop.load()) {
        sockaddr_in cli{}; socklen_t cl=sizeof(cli);
        int cfd = ::accept(lf,(sockaddr*)&cli,&cl);
        if (cfd<0) {
            if (errno==EINTR && g_stop.load()) break;
            if (errno==EINTR) continue;
            perror("accept"); continue;
        }
        char buffer[1024];
        int bytes_read = recv(cfd, buffer, sizeof(buffer), 0);
        if (bytes_read > 0 && strncmp(buffer, "GET /health_check", 17) == 0) {
            handle_health_check(cfd);
        } else {
            submit_socket(cfd, args.p_lines, core);
        }
    }
    ::close(lf);
    core.stop(); core.join();
    return 0;
}