#!/usr/bin/env python3
import re
import sys
import csv
from pathlib import Path
def convert_health_log_to_csv(log_file, csv_file):
    """Convert lb_health.log format to CSV"""
    pattern = r'ts_ms=(\d+)\s+backend=(\d+)\s+ip=([\d.]+)\s+port=(\d+)\s+ok=([01])\s+rtt_ms=(\d+)'
    rows = []
    try:
        with open(log_file, 'r') as f:
            for line_num, line in enumerate(f, 1):
                line = line.strip()
                if not line:
                    continue
                match = re.match(pattern, line)
                if match:
                    timestamp_ms, backend_id, ip, port, healthy, rtt_ms = match.groups()
                    rows.append([
                        int(timestamp_ms),
                        int(backend_id),
                        ip,
                        int(port),
                        int(healthy),
                        int(rtt_ms)
                    ])
                else:
                    print(f"Warning: Could not parse line {line_num}: {line}", file=sys.stderr)
        with open(csv_file, 'w', newline='') as csvfile:
            writer = csv.writer(csvfile)
            writer.writerow(['timestamp_ms', 'backend_id', 'ip', 'port', 'healthy', 'rtt_ms'])
            writer.writerows(rows)
        print(f"Converted {len(rows)} health check entries to {csv_file}")
    except FileNotFoundError:
        print(f"Error: {log_file} not found", file=sys.stderr)
        return False
    except Exception as e:
        print(f"Error converting health log: {e}", file=sys.stderr)
        return False
    return True
def main():
    if len(sys.argv) > 1:
        log_file = sys.argv[1]
    else:
        log_file = "lb_health.log"
    if len(sys.argv) > 2:
        csv_file = sys.argv[2]
    else:
        csv_file = "health_logs.csv"
    success = convert_health_log_to_csv(log_file, csv_file)
    sys.exit(0 if success else 1)
if __name__ == "__main__":
    main()