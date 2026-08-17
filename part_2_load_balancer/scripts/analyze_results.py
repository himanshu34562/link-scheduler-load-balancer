#!/usr/bin/env python3
import csv
import os
import argparse
from collections import defaultdict
def load_and_analyze_results(results_dir):
    """Load and analyze experiment results using basic Python"""
    summary_file = os.path.join(results_dir, 'summary.csv')
    if not os.path.exists(summary_file):
        print(f"❌ Summary file not found: {summary_file}")
        return None
    data = []
    with open(summary_file, 'r') as f:
        reader = csv.DictReader(f)
        for row in reader:
            row['clients'] = int(row['clients'])
            row['servers_up_avg'] = float(row['servers_up_avg'])
            row['servers_down_avg'] = float(row['servers_down_avg'])
            row['avg_rtt_ms'] = float(row['avg_rtt_ms'])
            row['total_health_checks'] = int(row['total_health_checks'])
            row['experiment_duration'] = float(row['experiment_duration'])
            data.append(row)
    return data
def create_text_analysis(data, output_dir):
    """Create comprehensive text-based analysis"""
    report_file = os.path.join(output_dir, 'analysis_report.txt')
    by_algo = defaultdict(list)
    for row in data:
        by_algo[row['algorithm']].append(row)
    with open(report_file, 'w') as f:
        f.write("🔬 LOAD BALANCER PERFORMANCE ANALYSIS\n")
        f.write("=" * 50 + "\n\n")
        algorithms = list(by_algo.keys())
        client_counts = sorted(list(set(row['clients'] for row in data)))
        f.write(f"📊 EXPERIMENT OVERVIEW\n")
        f.write(f"Algorithms tested: {', '.join(a.upper() for a in algorithms)}\n")
        f.write(f"Client loads tested: {client_counts}\n")
        f.write(f"Total experiments: {len(data)}\n\n")
        f.write("📈 PERFORMANCE COMPARISON TABLE\n")
        f.write("-" * 80 + "\n")
        f.write(f"{'Algorithm':<8} {'Clients':<7} {'Servers UP':<11} {'RTT (ms)':<9} {'Failures':<9} {'Health Checks':<13}\n")
        f.write("-" * 80 + "\n")
        for algo in sorted(algorithms):
            for row in sorted(by_algo[algo], key=lambda x: x['clients']):
                f.write(f"{algo.upper():<8} {row['clients']:<7} {row['servers_up_avg']:<11.1f} "
                       f"{row['avg_rtt_ms']:<9.1f} {row['servers_down_avg']:<9.1f} {row['total_health_checks']:<13}\n")
        f.write("\n")
        f.write("📊 SCALING ANALYSIS\n")
        f.write("-" * 30 + "\n")
        for algo in sorted(algorithms):
            algo_data = sorted(by_algo[algo], key=lambda x: x['clients'])
            f.write(f"\n{algo.upper()} Algorithm Performance:\n")
            clients = [row['clients'] for row in algo_data]
            server_ups = [row['servers_up_avg'] for row in algo_data]
            rtts = [row['avg_rtt_ms'] for row in algo_data]
            if len(clients) > 1:
                if server_ups[-1] < server_ups[0]:
                    avail_trend = "decreasing ↓"
                elif server_ups[-1] > server_ups[0]:
                    avail_trend = "increasing ↑"
                else:
                    avail_trend = "stable →"
                if rtts[-1] > rtts[0]:
                    rtt_trend = "increasing ↑"
                elif rtts[-1] < rtts[0]:
                    rtt_trend = "decreasing ↓"
                else:
                    rtt_trend = "stable →"
                f.write(f"  Server Availability: {avail_trend} ({server_ups[0]:.1f} → {server_ups[-1]:.1f})\n")
                f.write(f"  Response Time: {rtt_trend} ({rtts[0]:.1f}ms → {rtts[-1]:.1f}ms)\n")
            avg_availability = sum(server_ups) / len(server_ups)
            avg_rtt = sum(rtts) / len(rtts)
            f.write(f"  Average Server Availability: {avg_availability:.1f}/4 servers\n")
            f.write(f"  Average Response Time: {avg_rtt:.1f}ms\n")
        f.write(f"\n🏆 ALGORITHM COMPARISON\n")
        f.write("-" * 25 + "\n")
        for clients in client_counts:
            f.write(f"\nWith {clients} clients:\n")
            client_data = [row for row in data if row['clients'] == clients]
            if len(client_data) == 2:
                wrr_data = next((r for r in client_data if r['algorithm'] == 'wrr'), None)
                lc_data = next((r for r in client_data if r['algorithm'] == 'lc'), None)
                if wrr_data and lc_data:
                    if wrr_data['servers_up_avg'] > lc_data['servers_up_avg']:
                        f.write(f"  Server Availability: WRR wins ({wrr_data['servers_up_avg']:.1f} vs {lc_data['servers_up_avg']:.1f})\n")
                    elif lc_data['servers_up_avg'] > wrr_data['servers_up_avg']:
                        f.write(f"  Server Availability: LC wins ({lc_data['servers_up_avg']:.1f} vs {wrr_data['servers_up_avg']:.1f})\n")
                    else:
                        f.write(f"  Server Availability: Tie ({wrr_data['servers_up_avg']:.1f})\n")
                    if wrr_data['avg_rtt_ms'] < lc_data['avg_rtt_ms']:
                        f.write(f"  Response Time: WRR wins ({wrr_data['avg_rtt_ms']:.1f}ms vs {lc_data['avg_rtt_ms']:.1f}ms)\n")
                    elif lc_data['avg_rtt_ms'] < wrr_data['avg_rtt_ms']:
                        f.write(f"  Response Time: LC wins ({lc_data['avg_rtt_ms']:.1f}ms vs {wrr_data['avg_rtt_ms']:.1f}ms)\n")
                    else:
                        f.write(f"  Response Time: Tie ({wrr_data['avg_rtt_ms']:.1f}ms)\n")
        f.write(f"\n🥇 OVERALL PERFORMANCE SUMMARY\n")
        f.write("-" * 35 + "\n")
        overall_stats = {}
        for algo in algorithms:
            algo_data = by_algo[algo]
            overall_stats[algo] = {
                'avg_availability': sum(r['servers_up_avg'] for r in algo_data) / len(algo_data),
                'avg_rtt': sum(r['avg_rtt_ms'] for r in algo_data) / len(algo_data),
                'avg_failures': sum(r['servers_down_avg'] for r in algo_data) / len(algo_data)
            }
        best_availability_algo = max(overall_stats.keys(), key=lambda a: overall_stats[a]['avg_availability'])
        best_rtt_algo = min(overall_stats.keys(), key=lambda a: overall_stats[a]['avg_rtt'])
        most_stable_algo = min(overall_stats.keys(), key=lambda a: overall_stats[a]['avg_failures'])
        f.write(f"Best Overall Server Availability: {best_availability_algo.upper()} ({overall_stats[best_availability_algo]['avg_availability']:.2f}/4)\n")
        f.write(f"Best Overall Response Time: {best_rtt_algo.upper()} ({overall_stats[best_rtt_algo]['avg_rtt']:.1f}ms)\n")
        f.write(f"Most Stable Algorithm: {most_stable_algo.upper()} ({overall_stats[most_stable_algo]['avg_failures']:.2f} avg failures)\n")
        f.write(f"\n💡 RECOMMENDATIONS\n")
        f.write("-" * 20 + "\n")
        if best_availability_algo == best_rtt_algo:
            f.write(f"✅ Clear Winner: {best_availability_algo.upper()} excels in both availability and response time\n")
        else:
            f.write(f"📊 Mixed Results: {best_availability_algo.upper()} for availability, {best_rtt_algo.upper()} for response time\n")
            f.write(f"   Choose based on priority: availability vs response time\n")
        f.write(f"\nUse {algorithms[0].upper()} when: [Add your analysis based on results]\n")
        f.write(f"Use {algorithms[1].upper()} when: [Add your analysis based on results]\n")
    return report_file
def create_csv_summary(data, output_dir):
    """Create processed CSV summary for easy analysis"""
    summary_file = os.path.join(output_dir, 'processed_summary.csv')
    processed_data = []
    for row in data:
        processed_row = row.copy()
        processed_row['availability_percentage'] = (row['servers_up_avg'] / 4) * 100
        processed_row['failure_rate'] = (row['servers_down_avg'] / 4) * 100
        processed_row['health_check_rate'] = row['total_health_checks'] / row['experiment_duration']
        processed_data.append(processed_row)
    with open(summary_file, 'w', newline='') as f:
        if processed_data:
            writer = csv.DictWriter(f, fieldnames=processed_data[0].keys())
            writer.writeheader()
            writer.writerows(processed_data)
    return summary_file
def main():
    parser = argparse.ArgumentParser(description='Analyze load balancer experiment results (no external dependencies)')
    parser.add_argument('--input', default='experiment_results', help='Input directory with results')
    parser.add_argument('--output', default='analysis', help='Output directory for analysis')
    args = parser.parse_args()
    os.makedirs(args.output, exist_ok=True)
    print("📊 Load Balancer Performance Analysis (Text-based)")
    print("=" * 55)
    try:
        data = load_and_analyze_results(args.input)
        if not data:
            return 1
        print(f"📈 Loaded {len(data)} experiment results")
        report_file = create_text_analysis(data, args.output)
        summary_file = create_csv_summary(data, args.output)
        print(f"✅ Analysis complete! Generated:")
        print(f"   📄 {report_file}")
        print(f"   📊 {summary_file}")
        print(f"\n📋 Quick Summary:")
        algorithms = list(set(row['algorithm'] for row in data))
        client_counts = sorted(list(set(row['clients'] for row in data)))
        print(f"   Algorithms: {', '.join(a.upper() for a in algorithms)}")
        print(f"   Client loads: {client_counts}")
        print(f"   Total experiments: {len(data)}")
    except Exception as e:
        print(f"❌ Error: {e}")
        return 1
    return 0
if __name__ == "__main__":
    exit(main())