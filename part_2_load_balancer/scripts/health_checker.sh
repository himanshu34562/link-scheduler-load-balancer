#!/bin/bash
LB_IP="127.0.0.1"
LB_PORT="8000"
SERVERS=("127.0.0.1:9001" "127.0.0.1:9002" "127.0.0.1:9003" "127.0.0.1:9004")
LOG_FILE="health_check.log"
TIMEOUT=5
REQUESTS_LOG="requests.log"
THROUGHPUT_INTERVAL=60
check_server_health() {
    local server_ip=$1
    local server_port=$2
    if curl --silent --max-time $TIMEOUT "http://$server_ip:$server_port" > /dev/null; then
        echo "$(date): $server_ip:$server_port is UP" >> $LOG_FILE
    else
        echo "$(date): $server_ip:$server_port is DOWN" >> $LOG_FILE
    fi
}
check_lb_health() {
    if curl --silent --max-time $TIMEOUT "http://$LB_IP:$LB_PORT" > /dev/null; then
        echo "$(date): Load Balancer $LB_IP:$LB_PORT is UP" >> $LOG_FILE
    else
        echo "$(date): Load Balancer $LB_IP:$LB_PORT is DOWN" >> $LOG_FILE
    fi
}
track_requests() {
    local server_ip=$1
    local server_port=$2
    echo "$(date): Request to $server_ip:$server_port" >> $REQUESTS_LOG
}
log_throughput() {
    local total_requests=$(wc -l < $REQUESTS_LOG)
    local start_time=$(head -n 1 $REQUESTS_LOG | awk '{print $1 " " $2}')
    local end_time=$(tail -n 1 $REQUESTS_LOG | awk '{print $1 " " $2}')
    local start_timestamp=$(date -d "$start_time" +%s)
    local end_timestamp=$(date -d "$end_time" +%s)
    local duration=$((end_timestamp - start_timestamp))
    local throughput=$(echo "scale=2; $total_requests / $duration" | bc)
    echo "$(date): Throughput = $throughput requests/second" >> $LOG_FILE
    > $REQUESTS_LOG
}
while true; do
    check_lb_health
    for server in "${SERVERS[@]}"; do
        IFS=":" read -r server_ip server_port <<< "$server"
        check_server_health $server_ip $server_port
        track_requests $server_ip $server_port
    done
    sleep $THROUGHPUT_INTERVAL
    log_throughput
    sleep 60
done