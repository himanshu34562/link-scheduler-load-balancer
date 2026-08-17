CXX=g++
CXXFLAGS=-std=c++17 -O2 -pthread
all: sched_test
sched_test: scheduler_core.cpp
	$(CXX) $(CXXFLAGS) scheduler_core.cpp -o sched_test
clean:
	rm -f sched_test scheduler_metrics.csv
