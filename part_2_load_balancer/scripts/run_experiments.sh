#!/bin/bash
set -e
ALGORITHMS=("wrr" "lc")
CLIENT_COUNTS=(1 2 4 8)
EXPERIMENT_DURATION=15
RESULTS_DIR="experiment_results"
GREEN='\033[0;32m'
BLUE='\033[0;34m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m'
echo -e "${BLUE}🧪 Load Balancer Performance Experiments${NC}"
echo -e "${BLUE}=========================================${NC}"
echo ""
echo "Testing algorithms: ${ALGORITHMS[*]}"
echo "Client counts: ${CLIENT_COUNTS[*]}"
echo "Duration per experiment: ${EXPERIMENT_DURATION}s"
echo ""
mkdir -p $RESULTS_DIR
rm -f $RESULTS_DIR/*.csv $RESULTS_DIR/*.log 2>/dev/null || true
echo "algorithm,clients,servers_up_avg,servers_down_avg,avg_rtt_ms,total_health_checks,experiment_duration" > $RESULTS_DIR/summary.csv
run_experiment() {
    local algo=$1
    local clients=$2
    local exp_num=$3
    echo -e "${GREEN}🔬 Experiment ${exp_num}/8: ${algo} with ${clients} clients${NC}"
    pkill -f "./build" >/dev/null 2>&1 || true
    sleep 2
    rm -f lb_health.log health_logs.csv server_metrics.csv
    echo "  Starting load balancer and backends..."
    timeout ${EXPERIMENT_DURATION}s ./scripts/newscript.sh $algo $clients > /dev/null 2>&1 || true
    sleep 2
    pkill -f "./build" >/dev/null 2>&1 || true
    if [[ -f lb_health.log && -s lb_health.log ]]; then
        python3 scripts/convert_health_to_csv.py lb_health.log health_logs.csv >/dev/null 2>&1
        local metrics=$(python3 scripts/calculate_experiment_metrics.py --algo $algo --clients $clients)
        local exp_prefix="${algo}_c${clients}"
        cp health_logs.csv "$RESULTS_DIR/${exp_prefix}_health.csv" 2>/dev/null || true
        cp lb_health.log "$RESULTS_DIR/${exp_prefix}_health.log" 2>/dev/null || true
        cp server_metrics.csv "$RESULTS_DIR/${exp_prefix}_metrics.csv" 2>/dev/null || true
        echo "$metrics" >> $RESULTS_DIR/summary.csv
        echo -e "${YELLOW}  ✓ Results saved to ${RESULTS_DIR}/${exp_prefix}_*${NC}"
    else
        echo -e "${RED}  ✗ No health data generated${NC}"
        echo "$algo,$clients,0,0,0,0,$EXPERIMENT_DURATION" >> $RESULTS_DIR/summary.csv
    fi
    echo ""
}
exp_counter=1
for algo in "${ALGORITHMS[@]}"; do
    for clients in "${CLIENT_COUNTS[@]}"; do
        run_experiment $algo $clients $exp_counter
        ((exp_counter++))
    done
done
echo -e "${GREEN}🎉 All experiments completed!${NC}"
echo ""
echo -e "${BLUE}📊 Results summary:${NC}"
echo "Files generated in ${RESULTS_DIR}/:"
ls -la $RESULTS_DIR/ | head -10
echo ""
echo -e "${BLUE}📈 Analyze results:${NC}"
echo "# Text-based analysis (no dependencies):"
echo "python3 scripts/analyze_results.py --input $RESULTS_DIR --output analysis"
echo ""
echo "# Visual plots (requires matplotlib, pandas):"
echo "python3 scripts/plot_lb_results.py --input $RESULTS_DIR --output plots"
echo ""
echo -e "${BLUE}📋 View summary:${NC}"
echo "cat $RESULTS_DIR/summary.csv"