#include "proxy.hpp"
#include <sys/poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>
#include <cerrno>
#include <cstring>
void proxy_bidirectional(int a, int b, size_t buf_sz) {
    std::vector<char> bufA(buf_sz), bufB(buf_sz);
    bool a_open=true, b_open=true;
    while (a_open || b_open) {
        pollfd pfds[2];
        int nfds=0;
        if (a_open) { pfds[nfds++] = { a, POLLIN, 0 }; }
        if (b_open) { pfds[nfds++] = { b, POLLIN, 0 }; }
        int r = ::poll(pfds, nfds, 30000);
        if (r < 0) {
            if (errno==EINTR) continue;
            break;
        }
        if (r == 0) continue;
        if (a_open && (pfds[0].revents & POLLIN)) {
            ssize_t n = ::recv(a, bufA.data(), bufA.size(), 0);
            if (n <= 0) { a_open=false; shutdown(b, SHUT_WR); }
            else {
                const char* p = bufA.data(); size_t left = (size_t)n;
                while (left > 0) {
                    ssize_t w = ::send(b, p, left, 0);
                    if (w < 0) { if (errno==EINTR) continue; a_open=false; shutdown(b, SHUT_WR); break; }
                    left -= (size_t)w; p += w;
                }
            }
        }
        int idx_b = (a_open?1:0);
        if (b_open && (pfds[idx_b].revents & POLLIN)) {
            ssize_t n = ::recv(b, bufB.data(), bufB.size(), 0);
            if (n <= 0) { b_open=false; shutdown(a, SHUT_WR); }
            else {
                const char* p = bufB.data(); size_t left = (size_t)n;
                while (left > 0) {
                    ssize_t w = ::send(a, p, left, 0);
                    if (w < 0) { if (errno==EINTR) continue; b_open=false; shutdown(a, SHUT_WR); break; }
                    left -= (size_t)w; p += w;
                }
            }
        }
    }
}