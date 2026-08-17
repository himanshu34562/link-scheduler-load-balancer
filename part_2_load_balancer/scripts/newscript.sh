#!/bin/bash
set -e
SCHEDULER=$1
NUM_CLIENTS=$2
LB_IP="127.0.0.1"
LB_PORT=8000
SERVER1_PORT=9001
SERVER2_PORT=9002
SERVER3_PORT=9003
SERVER4_PORT=9004
if [[ -z "$SCHEDULER" || -z "$NUM_CLIENTS" ]]; then
    echo "Error: Missing required arguments."
    echo "Usage: ./newscript.sh <scheduler_policy> <num_clients>"
    exit 1
fi
if [[ "$SCHEDULER" != "wrr" && "$SCHEDULER" != "lc" && "$SCHEDULER" != "rr" && "$SCHEDULER" != "fcfs" ]]; then
    echo "Error: Invalid scheduler policy. Choose from 'wrr', 'lc', 'rr', or 'fcfs'."
    exit 1
fi
if ! [[ "$NUM_CLIENTS" =~ ^[0-9]+$ ]] || [ "$NUM_CLIENTS" -le 0 ]; then
    echo "Error: Invalid number of clients. Provide a positive integer."
    exit 1
fi
echo "Starting backend servers..."
./build/server/server --sched rr --quantum 50 --file data/big.txt --p 10 --port $SERVER1_PORT &
echo "Server started on port $SERVER1_PORT"
./build/server/server --sched rr --quantum 50 --file data/big.txt --p 10 --port $SERVER2_PORT &
echo "Server started on port $SERVER2_PORT"
./build/server/server --sched rr --quantum 50 --file data/big.txt --p 10 --port $SERVER3_PORT &
echo "Server started on port $SERVER3_PORT"
./build/server/server --sched rr --quantum 50 --file data/big.txt --p 10 --port $SERVER4_PORT &
echo "Server started on port $SERVER4_PORT"
echo "Starting load balancer on port $LB_PORT..."
./build/lb/lb --algo $SCHEDULER &
echo "Load balancer started with $SCHEDULER scheduling algorithm."
sleep 2
echo "Starting $NUM_CLIENTS clients..."
start_clients() {
  local num_clients=$1
  for (( i=1; i<=num_clients; i++ ))
  do
    ./build/client/client --host 127.0.0.1 --port 8000 --p 4 --put big.txt &
    echo "Client $i started with PUT operation"
  done
}
start_clients $NUM_CLIENTS
sleep 10
echo "All components started successfully!"
echo "- Load Balancer: port 8000"
echo "- Backend Servers: ports 9001-9004"
echo "- Clients: $NUM_CLIENTS PUT operations launched"
echo ""
if [[ -f lb_health.log ]]; then
    python3 scripts/convert_health_to_csv.py lb_health.log health_logs.csv
    echo "✓ Generated health_logs.csv from health monitoring data"
    echo "✓ Generated health_logs.csv - server status monitoring data"
else
    echo "⚠ No health log found yet - let system run longer for health data"
fi
echo ""
echo "System is running in background. Essential files generated:"
echo "- Health monitoring: lb_health.log (raw data)"
echo "- Server status CSV: health_logs.csv (parsed data)"
echo "- Backend metrics: server_metrics.csv"
echo ""
echo "Health monitoring includes:"
echo "  • Server UP/DOWN status tracking"
echo "  • Response time monitoring (RTT)"
echo "  • Continuous health check logging"
echo ""
echo "To stop all processes, run: pkill -f './build'"