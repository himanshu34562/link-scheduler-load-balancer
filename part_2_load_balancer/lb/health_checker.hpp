#pragma once
#include <string>
#include <thread>
#include <atomic>
#include "backend_manager.hpp"
class HealthChecker {
public:
    HealthChecker(BackendManager& mgr, const std::string& log_file, int interval_ms);
    void start();
    void stop();
    void join();
private:
    void run();
    BackendManager& mgr_;
    std::string log_file_;
    int interval_ms_;
    std::thread th_;
    std::atomic<bool> stop_{false};
};