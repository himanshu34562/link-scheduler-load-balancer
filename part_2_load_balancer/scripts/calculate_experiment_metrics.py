#!/usr/bin/env python3
import csv
import sys
import argparse
from collections import defaultdict
def calculate_metrics(health_csv_file, algo, clients):
    """Calculate key metrics from health monitoring data"""
    if not health_csv_file:
        return f"{algo},{clients},0,0,0,0,0"
    servers_up_total = 0
    servers_down_total = 0
    rtt_values = []
    total_checks = 0
    try:
        with open(health_csv_file, 'r') as f:
            reader = csv.DictReader(f)
            for row in reader:
                healthy = int(row['healthy'])
                rtt_ms = int(row['rtt_ms'])
                if healthy == 1:
                    servers_up_total += 1
                    if rtt_ms > 0:
                        rtt_values.append(rtt_ms)
                else:
                    servers_down_total += 1
                total_checks += 1
    except FileNotFoundError:
        return f"{algo},{clients},0,0,0,0,0"
    except Exception as e:
        print(f"Error processing {health_csv_file}: {e}", file=sys.stderr)
        return f"{algo},{clients},0,0,0,0,0"
    if total_checks == 0:
        return f"{algo},{clients},0,0,0,0,0"
    servers_up_avg = round(servers_up_total / total_checks * 4, 2)
    servers_down_avg = round(servers_down_total / total_checks * 4, 2)
    avg_rtt_ms = round(sum(rtt_values) / len(rtt_values), 2) if rtt_values else 0
    experiment_duration = 0
    try:
        with open(health_csv_file, 'r') as f:
            reader = csv.DictReader(f)
            timestamps = [int(row['timestamp_ms']) for row in reader]
            if len(timestamps) > 1:
                experiment_duration = round((max(timestamps) - min(timestamps)) / 1000, 1)
    except:
        experiment_duration = 15
    return f"{algo},{clients},{servers_up_avg},{servers_down_avg},{avg_rtt_ms},{total_checks},{experiment_duration}"
def main():
    parser = argparse.ArgumentParser(description='Calculate experiment metrics')
    parser.add_argument('--algo', required=True, help='Algorithm used (wrr/lc)')
    parser.add_argument('--clients', type=int, required=True, help='Number of clients')
    parser.add_argument('--health-csv', default='health_logs.csv', help='Health CSV file')
    args = parser.parse_args()
    result = calculate_metrics(args.health_csv, args.algo, args.clients)
    print(result)
if __name__ == "__main__":
    main()