#!/usr/bin/env python3
import csv
import sys
import re
from datetime import datetime, timedelta
from collections import defaultdict
import argparse
def analyze_server_status(health_csv_file, interval_seconds=5):
    """Analyze server up/down status at regular intervals"""
    servers_data = defaultdict(list)
    try:
        with open(health_csv_file, 'r') as f:
            reader = csv.DictReader(f)
            for row in reader:
                timestamp_ms = int(row['timestamp_ms'])
                backend_id = int(row['backend_id'])
                healthy = int(row['healthy'])
                rtt_ms = int(row['rtt_ms'])
                servers_data[backend_id].append({
                    'timestamp_ms': timestamp_ms,
                    'healthy': healthy,
                    'rtt_ms': rtt_ms
                })
    except FileNotFoundError:
        print(f"Error: {health_csv_file} not found", file=sys.stderr)
        return []
    if not servers_data:
        return []
    all_timestamps = []
    for backend_data in servers_data.values():
        all_timestamps.extend([d['timestamp_ms'] for d in backend_data])
    if not all_timestamps:
        return []
    start_time = min(all_timestamps)
    end_time = max(all_timestamps)
    interval_ms = interval_seconds * 1000
    summaries = []
    current_time = start_time
    while current_time < end_time:
        interval_end = current_time + interval_ms
        summary = {
            'interval_start_ms': current_time,
            'interval_end_ms': interval_end,
            'duration_seconds': interval_seconds,
            'servers_up': 0,
            'servers_down': 0,
            'avg_rtt_ms': 0,
            'server_details': {}
        }
        total_rtt = 0
        rtt_count = 0
        for backend_id, backend_data in servers_data.items():
            interval_checks = [d for d in backend_data if current_time <= d['timestamp_ms'] < interval_end]
            if interval_checks:
                latest_check = max(interval_checks, key=lambda x: x['timestamp_ms'])
                is_healthy = latest_check['healthy']
                rtt = latest_check['rtt_ms']
                if is_healthy:
                    summary['servers_up'] += 1
                else:
                    summary['servers_down'] += 1
                total_rtt += rtt
                rtt_count += 1
                summary['server_details'][f'server_{backend_id}'] = {
                    'status': 'UP' if is_healthy else 'DOWN',
                    'rtt_ms': rtt
                }
            else:
                summary['server_details'][f'server_{backend_id}'] = {
                    'status': 'UNKNOWN',
                    'rtt_ms': 0
                }
        if rtt_count > 0:
            summary['avg_rtt_ms'] = round(total_rtt / rtt_count, 2)
        summaries.append(summary)
        current_time = interval_end
    return summaries
def analyze_throughput(request_log_file):
    """Analyze throughput from load balancer request logs"""
    requests = []
    try:
        with open(request_log_file, 'r') as f:
            for line in f:
                line = line.strip()
                if not line:
                    continue
                start_match = re.match(r'START conn_id=(\d+) backend=(\d+) addr=([\d.]+):(\d+) start_ms=(\d+)', line)
                if start_match:
                    conn_id, backend, ip, port, start_ms = start_match.groups()
                    requests.append({
                        'conn_id': int(conn_id),
                        'backend': int(backend),
                        'ip': ip,
                        'port': int(port),
                        'start_ms': int(start_ms),
                        'end_ms': None,
                        'duration_ms': None
                    })
                    continue
                end_match = re.match(r'END conn_id=(\d+) backend=(\d+) duration_ms=(\d+)', line)
                if end_match:
                    conn_id, backend, duration_ms = end_match.groups()
                    for req in requests:
                        if req['conn_id'] == int(conn_id) and req['backend'] == int(backend):
                            req['duration_ms'] = int(duration_ms)
                            req['end_ms'] = req['start_ms'] + int(duration_ms)
                            break
    except FileNotFoundError:
        print(f"Warning: {request_log_file} not found - no throughput data available", file=sys.stderr)
        return {}
    if not requests:
        return {}
    completed_requests = [r for r in requests if r['duration_ms'] is not None]
    if not completed_requests:
        return {}
    total_requests = len(requests)
    completed_count = len(completed_requests)
    start_time = min(r['start_ms'] for r in requests)
    end_time = max(r['end_ms'] for r in completed_requests if r['end_ms'])
    total_duration_ms = end_time - start_time if end_time > start_time else 1
    throughput = {
        'total_requests': total_requests,
        'completed_requests': completed_count,
        'failed_requests': total_requests - completed_count,
        'success_rate': round(completed_count / total_requests * 100, 2) if total_requests > 0 else 0,
        'duration_ms': total_duration_ms,
        'duration_seconds': round(total_duration_ms / 1000, 2),
        'requests_per_second': round(completed_count / (total_duration_ms / 1000), 2) if total_duration_ms > 0 else 0,
        'avg_request_duration_ms': round(sum(r['duration_ms'] for r in completed_requests) / completed_count, 2) if completed_count > 0 else 0,
        'backend_distribution': {}
    }
    backend_stats = defaultdict(int)
    for req in completed_requests:
        backend_stats[req['backend']] += 1
    for backend, count in backend_stats.items():
        throughput['backend_distribution'][f'backend_{backend}'] = {
            'requests': count,
            'percentage': round(count / completed_count * 100, 2) if completed_count > 0 else 0
        }
    return throughput
def main():
    parser = argparse.ArgumentParser(description='Generate load balancer metrics')
    parser.add_argument('--health-csv', default='health_logs.csv', help='Health logs CSV file')
    parser.add_argument('--request-log', default='lb_requests.log', help='Request log file')
    parser.add_argument('--interval', type=int, default=5, help='Status interval in seconds')
    parser.add_argument('--output', default='lb_metrics_summary.csv', help='Output CSV file')
    args = parser.parse_args()
    print("🔍 Analyzing load balancer metrics...")
    server_summaries = analyze_server_status(args.health_csv, args.interval)
    throughput_data = analyze_throughput(args.request_log)
    with open(args.output, 'w', newline='') as csvfile:
        writer = csv.writer(csvfile)
        writer.writerow(['=== SERVER STATUS SUMMARY ==='])
        writer.writerow(['Interval_Start_MS', 'Interval_End_MS', 'Duration_Sec', 'Servers_UP', 'Servers_DOWN', 'Avg_RTT_MS', 'Server_Details'])
        for summary in server_summaries:
            details = '; '.join([f"{k}:{v['status']}({v['rtt_ms']}ms)" for k, v in summary['server_details'].items()])
            writer.writerow([
                summary['interval_start_ms'],
                summary['interval_end_ms'],
                summary['duration_seconds'],
                summary['servers_up'],
                summary['servers_down'],
                summary['avg_rtt_ms'],
                details
            ])
        writer.writerow([])
        writer.writerow(['=== THROUGHPUT SUMMARY ==='])
        if throughput_data:
            writer.writerow(['Metric', 'Value'])
            writer.writerow(['Total_Requests', throughput_data['total_requests']])
            writer.writerow(['Completed_Requests', throughput_data['completed_requests']])
            writer.writerow(['Failed_Requests', throughput_data['failed_requests']])
            writer.writerow(['Success_Rate_%', throughput_data['success_rate']])
            writer.writerow(['Duration_Seconds', throughput_data['duration_seconds']])
            writer.writerow(['Requests_Per_Second', throughput_data['requests_per_second']])
            writer.writerow(['Avg_Request_Duration_MS', throughput_data['avg_request_duration_ms']])
            writer.writerow([])
            writer.writerow(['=== BACKEND DISTRIBUTION ==='])
            writer.writerow(['Backend', 'Requests', 'Percentage'])
            for backend, stats in throughput_data['backend_distribution'].items():
                writer.writerow([backend, stats['requests'], f"{stats['percentage']}%"])
        else:
            writer.writerow(['Metric', 'Value'])
            writer.writerow(['Status', 'No request data available'])
    print(f"📊 Server Status Intervals: {len(server_summaries)}")
    if throughput_data:
        print(f"🚀 Throughput: {throughput_data['requests_per_second']} req/sec")
        print(f"✅ Success Rate: {throughput_data['success_rate']}%")
        print(f"⏱️  Avg Duration: {throughput_data['avg_request_duration_ms']}ms")
    print(f"📄 Detailed metrics saved to: {args.output}")
if __name__ == "__main__":
    main()