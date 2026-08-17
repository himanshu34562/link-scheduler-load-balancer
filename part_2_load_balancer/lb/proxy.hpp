#pragma once
#include <cstddef>
void proxy_bidirectional(int fd_a, int fd_b, size_t buf_sz=65536);