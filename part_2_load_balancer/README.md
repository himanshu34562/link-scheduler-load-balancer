# Load Balancer with Health Monitoring - Part B

**Authors:** Riya Singh (2025JCS2058), Himanshu Singh (2025JCS2062)  
**Assignment:** COL724/7524 Assignment 2 - Part B

## Overview

This project implements a **transparent TCP load balancer** that distributes client requests across multiple backend servers using two load balancing algorithms:
- **Weighted Round Robin (WRR)** - Distributes requests based on server response times
- **Least Connections (LC)** - Routes requests to servers with fewest active connections

The system includes comprehensive **health monitoring**, **performance metrics collection**, and **experimental analysis tools** for comparing algorithm performance under varying loads.

## Architecture

```
┌─────────────┐    ┌──────────────────┐    ┌─────────────────┐
│   Clients   │───▶│  Load Balancer   │───▶│ Backend Servers │
│  (1,2,4,8)  │    │   (Port 8000)    │    │ (Ports 9001-4)  │
└─────────────┘    └──────────────────┘    └─────────────────┘
                           │
                           ▼
                   ┌──────────────────┐
                   │ Health Monitor   │
                   │ + Metrics        │
                   └──────────────────┘
```

### Components

- **Load Balancer** (`lb/`) - Main load balancing logic with WRR/LC algorithms
- **Backend Servers** (`server/`) - Multithreaded servers supporting PUT/GET file operations
- **Health Checker** - Continuous monitoring of backend server status  
- **Metrics Collection** - Performance data gathering and analysis
- **Client** (`client/`) - Test client for generating load
- **Experimental Suite** - Automated testing and analysis framework

## Build Instructions

### Prerequisites

- **Linux** system (tested on Ubuntu)
- **g++** with C++17 support
- **CMake** ≥ 3.10
- **Python 3** for analysis scripts

### Build Steps

```bash
# 1. Clean previous builds (if any)
rm -rf build/

# 2. Create and configure build directory
mkdir build
cd build

# 3. Configure with CMake
cmake ..

# 4. Compile all components
make -j

# 5. Verify build
cd ..
ls build/*/
# Expected: build/lb/lb, build/server/server, build/client/client
```

### Build Output

After successful build, you should see:
```
build/
├── lb/lb                 # Load balancer executable
├── server/server         # Backend server executable  
├── client/client         # Test client executable
└── common/libcommon.a    # Shared library
```

## Configuration

### Main Configuration File (`config.json`)

```json
{
  "lb_ip": "127.0.0.1",
  "lb_port": 8000,
  "server1_ip": "127.0.0.1",
  "server1_port": 9001,
  "server2_ip": "127.0.0.1", 
  "server2_port": 9002,
  "server3_ip": "127.0.0.1",
  "server3_port": 9003,
  "server4_ip": "127.0.0.1",
  "server4_port": 9004,
  "server_threads": 4,
  "lb_algo": "wrr",
  "lb_health_log": "lb_health.log",
  "lb_hc_interval_ms": 1000
}
```

### Configuration Parameters

| Parameter | Description | Default |
|-----------|-------------|---------|
| `lb_ip` | Load balancer IP address | `127.0.0.1` |
| `lb_port` | Load balancer port | `8000` |
| `server1-4_ip` | Backend server IP addresses | `127.0.0.1` |
| `server1-4_port` | Backend server ports | `9001-9004` |
| `server_threads` | Worker threads per server | `4` |
| `lb_algo` | Load balancing algorithm (`wrr`/`lc`) | `wrr` |
| `lb_health_log` | Health monitoring log file | `lb_health.log` |
| `lb_hc_interval_ms` | Health check interval | `1000ms` |

## Running Instructions

### Option 1: Automated Experimental Suite (Recommended)

#### Run All 8 Experiments
```bash
# Run complete test suite: WRR & LC with 1,2,4,8 clients
./scripts/run_experiments.sh
```

This executes:
- **WRR algorithm**: 1, 2, 4, 8 clients (4 experiments)
- **LC algorithm**: 1, 2, 4, 8 clients (4 experiments)  
- **15 seconds** per experiment (configurable)
- **Automatic data collection** and organization

#### Analyze Results

##### Option 1: Text-Based Analysis (No Dependencies)
```bash
# Generate comprehensive text analysis and processed CSV data
python3 scripts/analyze_results.py --input experiment_results --output analysis

# View detailed performance report
cat analysis/analysis_report.txt

# View enhanced CSV data with derived metrics
cat analysis/processed_summary.csv
```

##### Option 2: Visual Plot Generation

###### Quick Plots (Matplotlib Only - Recommended)
```bash
# Generate plots using only matplotlib (no pandas/seaborn required)
python3 scripts/simple_plots.py --input experiment_results --output plots

# List generated plot files
ls plots/
# Expected output:
#   scaling_comparison.png      - Performance vs client load curves  
#   algorithm_comparison.png    - WRR vs LC side-by-side bars

# View plots (example commands)
# On Linux with GUI:
eog plots/scaling_comparison.png
eog plots/algorithm_comparison.png

# Or copy to local machine for viewing:
scp user@server:/path/to/lb_p2/plots/*.png ./local_plots/
```

###### Advanced Plots (Full Dependencies)
```bash
# Install all plotting dependencies (one-time setup)
pip3 install matplotlib pandas seaborn

# Generate advanced visual plots with more features
python3 scripts/plot_lb_results.py --input experiment_results --output plots

# Additional files generated:
#   algorithm_scaling_comparison.png     - Enhanced scaling plots
#   algorithm_direct_comparison.png      - Enhanced comparison plots  
#   experiment_summary.txt               - Detailed plot descriptions
```

##### Alternative: Create Simple CSV Plots (If Dependencies Unavailable)
```bash
# Generate CSV data suitable for Excel/external plotting tools
python3 scripts/analyze_results.py --input experiment_results --output analysis

# The processed_summary.csv can be imported into:
# - Excel/LibreOffice Calc for manual plotting
# - Google Sheets for web-based visualization  
# - Any plotting tool that accepts CSV input

# View the plottable data
head -10 analysis/processed_summary.csv
```

### Option 2: Manual Single Experiments

#### Test WRR Algorithm
```bash
./scripts/newscript.sh wrr 1    # WRR with 1 client
./scripts/newscript.sh wrr 2    # WRR with 2 clients
./scripts/newscript.sh wrr 4    # WRR with 4 clients  
./scripts/newscript.sh wrr 8    # WRR with 8 clients
```

#### Test LC Algorithm
```bash
./scripts/newscript.sh lc 1     # LC with 1 client
./scripts/newscript.sh lc 2     # LC with 2 clients
./scripts/newscript.sh lc 4     # LC with 4 clients
./scripts/newscript.sh lc 8     # LC with 8 clients
```

### Option 3: Manual Component Testing

#### Start Load Balancer Only
```bash
# Start with WRR algorithm
./build/lb/lb --algo wrr

# Start with LC algorithm  
./build/lb/lb --algo lc
```

#### Start Backend Servers Individually
```bash
# Terminal 1: Server on port 9001
./build/server/server --sched rr --quantum 50 --file data/big.txt --p 10 --port 9001

# Terminal 2: Server on port 9002
./build/server/server --sched rr --quantum 50 --file data/big.txt --p 10 --port 9002

# Terminal 3: Server on port 9003
./build/server/server --sched rr --quantum 50 --file data/big.txt --p 10 --port 9003

# Terminal 4: Server on port 9004
./build/server/server --sched rr --quantum 50 --file data/big.txt --p 10 --port 9004
```

#### Test with Client
```bash
# PUT operation (upload file)
./build/client/client --host 127.0.0.1 --port 8000 --p 4 --put big.txt

# GET operation (download file)
./build/client/client --host 127.0.0.1 --port 8000 --p 4 --get big.txt --save retrieved.txt
```

## Health-Check Design

### Overview
The load balancer implements a sophisticated health monitoring system to ensure requests are only routed to healthy backend servers.

### Health Check Architecture

```
┌──────────────────┐     ┌─────────────────┐     ┌─────────────────┐
│  Health Checker  │────▶│ Backend Server  │────▶│  Health Status  │
│     Thread       │     │    (9001-4)     │     │   Database      │
└──────────────────┘     └─────────────────┘     └─────────────────┘
         │                         │                         │
         │                         ▼                         ▼
         │               HTTP Health Request          Status: UP/DOWN
         │               "GET /health_check"          RTT: X milliseconds
         │                         │                         │
         └─────────────────────────┼─────────────────────────┘
                                   ▼
                          ┌─────────────────┐
                          │ Load Balancing  │
                          │   Decisions     │
                          └─────────────────┘
```

### Health Check Protocol

1. **Request Format**: 
   ```http
   GET /health_check HTTP/1.1\r\n\r\n
   ```

2. **Server Response**:
   ```http
   HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\nServer is healthy!
   ```

3. **Check Frequency**: Every 1000ms (configurable via `lb_hc_interval_ms`)

### Health Metrics Collected

| Metric | Description | Usage |
|--------|-------------|-------|
| **Health Status** | UP (1) or DOWN (0) | Route filtering |
| **RTT (Round Trip Time)** | Response time in milliseconds | WRR weight calculation |
| **Success Count** | Cumulative successful checks | Reliability tracking |
| **Failure Count** | Cumulative failed checks | Failure rate analysis |
| **Active Connections** | Current client connections | LC algorithm input |

### Algorithm Integration

#### Weighted Round Robin (WRR)
- Uses **RTT values** to calculate server weights
- Formula: `weight = max(1, 1000 / rtt_ms)`
- Lower RTT = Higher weight = More requests
- Only healthy servers (status=UP) receive requests

#### Least Connections (LC)  
- Uses **active connection count** + RTT for scoring
- Formula: `score = active_connections * 1000 + rtt_ms`
- Lower score = Fewer connections + Better response time
- Routes to server with lowest score

### Health Data Storage

#### Raw Health Log (`lb_health.log`)
```
ts_ms=1234567 backend=0 ip=127.0.0.1 port=9001 ok=1 rtt_ms=5
ts_ms=1234568 backend=1 ip=127.0.0.1 port=9002 ok=1 rtt_ms=12
ts_ms=1234569 backend=2 ip=127.0.0.1 port=9003 ok=0 rtt_ms=1000
ts_ms=1234570 backend=3 ip=127.0.0.1 port=9004 ok=1 rtt_ms=8
```

#### Processed Health CSV (`health_logs.csv`)
```csv
timestamp_ms,backend_id,ip,port,healthy,rtt_ms
1234567,0,127.0.0.1,9001,1,5
1234568,1,127.0.0.1,9002,1,12
1234569,2,127.0.0.1,9003,0,1000
1234570,3,127.0.0.1,9004,1,8
```

### Failure Detection & Recovery

#### Failure Detection
- **Connection timeout**: 200ms for health checks
- **Response timeout**: No response within timeout = DOWN
- **HTTP validation**: Must receive "200 OK" response
- **Persistent failures**: Multiple consecutive failures

#### Recovery Handling
- **Automatic recovery**: Servers automatically return to UP when healthy
- **No manual intervention**: Self-healing system
- **Graceful degradation**: Load balancer continues with remaining healthy servers
- **Full failure handling**: If all servers down, returns error to clients

## Results and Analysis

### Generated Files

After running experiments, the following files are created:

#### Experiment Data
```
experiment_results/
├── summary.csv              # Master results: all algorithms & client counts
├── wrr_c1_health.csv       # WRR with 1 client - detailed health data
├── wrr_c2_health.csv       # WRR with 2 clients - detailed health data
├── wrr_c4_health.csv       # WRR with 4 clients - detailed health data
├── wrr_c8_health.csv       # WRR with 8 clients - detailed health data
├── lc_c1_health.csv        # LC with 1 client - detailed health data
├── lc_c2_health.csv        # LC with 2 clients - detailed health data
├── lc_c4_health.csv        # LC with 4 clients - detailed health data
├── lc_c8_health.csv        # LC with 8 clients - detailed health data
└── [corresponding .log files]
```

#### Analysis Reports
```
analysis/
├── analysis_report.txt      # Comprehensive performance analysis
├── processed_summary.csv    # Enhanced metrics with derived values
└── recommendations.txt      # Algorithm selection guidance
```

#### Visual Plots (if matplotlib available)
```
plots/
├── algorithm_scaling_comparison.png     # Performance vs client load
├── algorithm_direct_comparison.png      # WRR vs LC side-by-side  
├── server_availability_trends.png       # Health monitoring over time
└── experiment_summary.txt               # Plot descriptions
```

### Key Performance Metrics

| Metric | Description | Good Values |
|--------|-------------|-------------|
| **Server Availability** | Average servers UP (out of 4) | > 3.5 |
| **Response Time** | Average RTT in milliseconds | < 50ms |
| **Failure Rate** | Average servers DOWN (out of 4) | < 0.5 |
| **Health Check Success** | % of successful health checks | > 95% |
| **Load Distribution** | Request spread across servers | Balanced |

### Interpreting Results

#### Algorithm Comparison
- **WRR Strengths**: Consistent server utilization, RTT-aware routing
- **LC Strengths**: Connection-aware routing, better under high load
- **Performance Patterns**: Look for scaling behavior as client count increases

#### Scaling Analysis  
- **1-2 Clients**: Both algorithms should perform similarly
- **4 Clients**: Differences start to emerge
- **8 Clients**: Clear performance distinctions visible

#### Health Monitoring Insights
- **Consistent RTT**: Indicates stable server performance
- **High Availability**: Shows system reliability  
- **Recovery Patterns**: How quickly servers return after failure

## Troubleshooting

### Common Issues

#### Build Problems
```bash
# Missing dependencies
sudo apt-get update
sudo apt-get install build-essential cmake g++

# Permission issues
chmod +x scripts/*.sh
chmod +x scripts/*.py
```

#### Runtime Issues
```bash
# Ports already in use
pkill -f "./build"
netstat -tulpn | grep :8000

# No health data generated
# Check if servers are starting properly
ps aux | grep server

# Health check failures
# Verify server health check endpoint
curl http://127.0.0.1:9001/health_check
```

#### Analysis Problems
```bash
# Missing Python modules for plotting
pip3 install matplotlib pandas seaborn

# If pip install fails (network/proxy issues), use text analysis instead:
python3 scripts/analyze_results.py --input experiment_results --output analysis

# No experiment data
ls experiment_results/
# Re-run: ./scripts/run_experiments.sh

# Permission denied on scripts
chmod +x scripts/run_experiments.sh

# Plot generation fails due to missing pandas/seaborn
# Option 1: Use simple matplotlib-only plots:
python3 scripts/simple_plots.py --input experiment_results --output plots

# Option 2: Use text analysis instead:
python3 scripts/analyze_results.py --input experiment_results --output analysis
cat analysis/analysis_report.txt

# Check matplotlib availability:
python3 -c "import matplotlib; print('✅ matplotlib available')"
```

### Debug Mode

#### Verbose Logging
```bash
# Enable debug output
export LB_DEBUG=1
./scripts/newscript.sh wrr 4

# Check detailed logs
tail -f lb_health.log
tail -f server_metrics.csv
```

#### Manual Component Testing
```bash
# Test individual components
./build/server/server --help
./build/client/client --help
./build/lb/lb --help

# Test connectivity
telnet 127.0.0.1 8000
telnet 127.0.0.1 9001
```

## Advanced Usage

### Custom Experiments

#### Modify Experiment Parameters
Edit `scripts/run_experiments.sh`:
```bash
EXPERIMENT_DURATION=30      # Longer experiments
CLIENT_COUNTS=(1 4 8 16)   # Different client loads
ALGORITHMS=("wrr" "lc")     # Add more algorithms
```

#### Custom Analysis
```bash
# Analyze specific experiments
python3 scripts/analyze_results.py \
  --input experiment_results \
  --output custom_analysis \
  --filter-algo wrr \
  --filter-clients 4,8
```

### Performance Tuning

#### Load Balancer Tuning
- **Health Check Interval**: Adjust `lb_hc_interval_ms` in config
- **Connection Timeout**: Modify in `backend_manager.cpp`
- **Worker Threads**: Tune accept worker count in `main.cpp`

#### Backend Server Tuning  
- **Worker Threads**: Set via `server_threads` in config
- **Scheduling Policy**: Choose between FCFS/SJF/RR
- **Packetization**: Adjust `--p` parameter for different workloads

## Contributing

### Code Structure
```
lb_p2/
├── build/                  # Compiled binaries (generated)
├── client/                 # Test client implementation
├── common/                 # Shared utilities and protocol
├── lb/                     # Load balancer core logic
├── server/                 # Backend server implementation
├── scripts/                # Experimental and analysis scripts
├── experiment_results/     # Experimental data (generated)
├── analysis/              # Analysis reports (generated)
├── plots/                 # Visualization outputs (generated)
├── config.json            # Main configuration file
├── README.md              # This file
├── QUICK_START.md         # Quick usage guide
└── EXPERIMENT_GUIDE.md    # Detailed experimental procedures
```

### Adding New Features

1. **New Load Balancing Algorithm**: Implement in `backend_manager.cpp`
2. **Additional Metrics**: Extend health checker in `health_checker.cpp`  
3. **New Analysis**: Add functions to `analyze_results.py`
4. **Custom Plots**: Extend `plot_lb_results.py`

## License

This project is part of academic coursework for COL724/7524 at IIT Delhi.

## Contact

For questions or issues, refer to course materials or contact the instructor.