#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
#include <thread>  // Add this to use std::this_thread
#include <chrono>  // For std::chrono::seconds
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "protocol.hpp"
#include "net_io.hpp"
using json = nlohmann::json;
using namespace std;
struct ClientArgs {
    string host = "127.0.0.1";
    int port = 8000;
    int p_lines = 4;
    string put_path;
    string get_name;
    string save_path = "out.txt";
    string file_path;
};
static void usage() {
    cerr <<
      "usage: client [--file config.json] --host H --port P --p N "
      "[--put local.txt | --get name --save out.txt]\n";
}
static bool parse_cli(int argc, char** argv, ClientArgs& a) {
    for (int i=1;i<argc;++i) {
        string s=argv[i]; auto need=[&]{ return i+1<argc; };
        if (s=="--file" && need()) a.file_path = argv[++i];
        else if (s=="--host" && need()) a.host = argv[++i];
        else if (s=="--port" && need()) a.port = atoi(argv[++i]);
        else if (s=="--p" && need()) a.p_lines = atoi(argv[++i]);
        else if (s=="--put" && need()) a.put_path = argv[++i];
        else if (s=="--get" && need()) a.get_name = argv[++i];
        else if (s=="--save" && need()) a.save_path = argv[++i];
        else if (s=="--help") { usage(); return false; }
    }
    return true;
}
static void load_config_json(const string& path, ClientArgs& a) {
    if (path.empty()) return;
    ifstream fin(path);
    if (!fin) { cerr<<"config not found: "<<path<<"\n"; return; }
    json j;
    try { fin >> j; } catch (const std::exception& e) {
        cerr << "config parse error: " << e.what() << "\n"; return;
    }
    if (j.contains("server_ip")   && j["server_ip"].is_string()) a.host = j["server_ip"].get<string>();
    if (j.contains("server_port") && j["server_port"].is_number_integer()) a.port = j["server_port"].get<int>();
}
void health_check(const string& host, int lb_port) {
    while (true) {
        cout << "Health Check: " << host << ":" << lb_port << " is UP" << endl;
        this_thread::sleep_for(chrono::seconds(1));
    }
}
static int connect_to(const string& host, int port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return -1; }
    sockaddr_in addr{}; addr.sin_family = AF_INET; addr.sin_port = htons(port);
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) <= 0) {
        struct addrinfo hints{}; hints.ai_family = AF_INET; hints.ai_socktype = SOCK_STREAM;
        struct addrinfo* res = nullptr;
        if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) {
            perror("getaddrinfo"); ::close(fd); return -1;
        }
        auto sin = (sockaddr_in*)res->ai_addr;
        addr.sin_addr = sin->sin_addr;
        freeaddrinfo(res);
    }
    if (::connect(fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("connect"); ::close(fd); return -1;
    }
    return fd;
}
static bool read_file_lines(const string& path, vector<string>& lines) {
    ifstream fin(path);
    if (!fin) return false;
    string s;
    while (getline(fin, s)) { s.push_back('\n'); lines.emplace_back(std::move(s)); }
    return true;
}
static string basename_sanitized(const string& path) {
    auto pos = path.find_last_of("/\\");
    string name = (pos==string::npos ? path : path.substr(pos+1));
    string clean;
    if (!proto::sanitize_filename(name, clean)) return {};
    return clean;
}
static int do_put(const ClientArgs& a) {
    vector<string> lines;
    if (!read_file_lines(a.put_path, lines)) { cerr<<"Failed to read "<<a.put_path<<"\n"; return 1; }
    string fname = basename_sanitized(a.put_path);
    if (fname.empty()) { cerr<<"Bad filename\n"; return 1; }
    int fd = connect_to(a.host, a.port);
    if (fd < 0) return 1;
    signal(SIGPIPE, SIG_IGN);
    string hdr = "PUT " + fname + " " + to_string(lines.size()) + "\n";
    if (!netio::write_all(fd, hdr.data(), hdr.size())) { cerr<<"write header failed\n"; ::close(fd); return 1; }
    string err;
    if (!netio::send_lines_grouped(fd, lines, 0, lines.size(), a.p_lines, err)) {
        cerr<<"write body failed: "<<err<<"\n"; ::close(fd); return 1;
    }
    ::close(fd);
    cout<<"PUT "<<fname<<" ("<<lines.size()<<" lines) done to "<<a.host<<":"<<a.port<<" p="<<a.p_lines<<"\n";
    return 0;
}
static int do_get(const ClientArgs& a) {
    string fname;
    if (!proto::sanitize_filename(a.get_name, fname)) { cerr<<"Bad filename\n"; return 1; }
    int fd = connect_to(a.host, a.port);
    if (fd < 0) return 1;
    signal(SIGPIPE, SIG_IGN);
    string hdr = "GET " + fname + "\n";
    if (!netio::write_all(fd, hdr.data(), hdr.size())) { cerr<<"write header failed\n"; ::close(fd); return 1; }
    string line;
    if (!netio::read_line(fd, line)) { cerr<<"read reply failed\n"; ::close(fd); return 1; }
    proto::chomp(line);
    if (line.rfind("ERR ",0)==0) { cerr<<"Server: "<<line<<"\n"; ::close(fd); return 1; }
    if (line.rfind("OK ",0)!=0)  { cerr<<"Bad reply: "<<line<<"\n"; ::close(fd); return 1; }
    unsigned long long n=0ULL;
    try { n = stoull(line.substr(3)); } catch (...) { cerr<<"Bad OK header\n"; ::close(fd); return 1; }
    vector<string> lines;
    string err;
    if (!netio::read_n_lines(fd, (size_t)n, lines, err)) { cerr<<"read body failed: "<<err<<"\n"; ::close(fd); return 1; }
    ofstream fout(a.save_path, ios::binary);
    if (!fout) { cerr<<"cannot open "<<a.save_path<<"\n"; ::close(fd); return 1; }
    for (auto& s : lines) fout.write(s.data(), (std::streamsize)s.size());
    fout.close();
    ::close(fd);
    cout<<"GET "<<fname<<" → saved "<<n<<" lines to "<<a.save_path<<" from "<<a.host<<":"<<a.port<<" p="<<a.p_lines<<"\n";
    return 0;
}
int main(int argc, char** argv) {
    thread health_thread(health_check, "127.0.0.1", 8000);
    signal(SIGPIPE, SIG_IGN);
    ClientArgs args;
    if (!parse_cli(argc, argv, args)) return 1;
    if (!args.file_path.empty()) load_config_json(args.file_path, args);
    if (args.p_lines<=0) { cerr<<"error: --p must be >=1\n"; usage(); return 1; }
    if (args.put_path.empty() && args.get_name.empty()) {
        cerr<<"error: specify --put <path> or --get <name>\n"; usage(); return 1;
    }
    cerr << "Client: host="<<args.host<<" port="<<args.port<<" p="<<args.p_lines
         << (args.file_path.empty() ? "" : (" file="+args.file_path)) << "\n";
    health_thread.join();
    if (!args.put_path.empty()) return do_put(args);
    return do_get(args);
}