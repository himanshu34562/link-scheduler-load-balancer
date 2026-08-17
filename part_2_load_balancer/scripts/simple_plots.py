#!/usr/bin/env python3
import csv
import matplotlib.pyplot as plt
import os
import argparse
from collections import defaultdict
def load_csv_data(csv_file):
    """Load experiment results from CSV using only built-in libraries"""
    data = []
    with open(csv_file, 'r') as f:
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
def create_scaling_plot(data, output_dir):
    """Create performance scaling plots using only matplotlib"""
    algorithms = list(set(row['algorithm'] for row in data))
    client_counts = sorted(list(set(row['clients'] for row in data)))
    fig, ((ax1, ax2), (ax3, ax4)) = plt.subplots(2, 2, figsize=(12, 10))
    fig.suptitle('Load Balancer Performance: Algorithm Scaling Comparison', fontsize=14, fontweight='bold')
    colors = ['#1f77b4', '#ff7f0e']
    markers = ['o', 's']
    for i, algo in enumerate(sorted(algorithms)):
        algo_data = [row for row in data if row['algorithm'] == algo]
        algo_data.sort(key=lambda x: x['clients'])
        clients = [row['clients'] for row in algo_data]
        servers_up = [row['servers_up_avg'] for row in algo_data]
        rtts = [row['avg_rtt_ms'] for row in algo_data]
        health_checks = [row['total_health_checks'] for row in algo_data]
        failures = [row['servers_down_avg'] for row in algo_data]
        ax1.plot(clients, servers_up, color=colors[i], marker=markers[i],
                linewidth=2, markersize=6, label=f'{algo.upper()}')
        ax2.plot(clients, rtts, color=colors[i], marker=markers[i],
                linewidth=2, markersize=6, label=f'{algo.upper()}')
        ax3.plot(clients, health_checks, color=colors[i], marker=markers[i],
                linewidth=2, markersize=6, label=f'{algo.upper()}')
        ax4.plot(clients, failures, color=colors[i], marker=markers[i],
                linewidth=2, markersize=6, label=f'{algo.upper()}')
    ax1.set_xlabel('Number of Clients')
    ax1.set_ylabel('Average Servers UP (out of 4)')
    ax1.set_title('Server Availability vs Client Load')
    ax1.legend()
    ax1.grid(True, alpha=0.3)
    ax1.set_ylim(0, 4.2)
    ax2.set_xlabel('Number of Clients')
    ax2.set_ylabel('Average RTT (ms)')
    ax2.set_title('Response Time vs Client Load')
    ax2.legend()
    ax2.grid(True, alpha=0.3)
    ax3.set_xlabel('Number of Clients')
    ax3.set_ylabel('Total Health Checks')
    ax3.set_title('Monitoring Activity vs Client Load')
    ax3.legend()
    ax3.grid(True, alpha=0.3)
    ax4.set_xlabel('Number of Clients')
    ax4.set_ylabel('Average Servers DOWN (out of 4)')
    ax4.set_title('System Failures vs Client Load')
    ax4.legend()
    ax4.grid(True, alpha=0.3)
    plt.tight_layout()
    output_file = os.path.join(output_dir, 'scaling_comparison.png')
    plt.savefig(output_file, dpi=150, bbox_inches='tight')
    print(f"📈 Generated: {output_file}")
    plt.close()
def create_comparison_plot(data, output_dir):
    """Create algorithm comparison bar chart"""
    algorithms = sorted(list(set(row['algorithm'] for row in data)))
    client_counts = sorted(list(set(row['clients'] for row in data)))
    if len(algorithms) != 2:
        print("Warning: Expected 2 algorithms for comparison, found:", algorithms)
        return
    fig, ((ax1, ax2), (ax3, ax4)) = plt.subplots(2, 2, figsize=(12, 10))
    fig.suptitle('Algorithm Comparison: WRR vs LC Performance', fontsize=14, fontweight='bold')
    algo1_data = sorted([row for row in data if row['algorithm'] == algorithms[0]], key=lambda x: x['clients'])
    algo2_data = sorted([row for row in data if row['algorithm'] == algorithms[1]], key=lambda x: x['clients'])
    x_pos = range(len(client_counts))
    width = 0.35
    colors = ['skyblue', 'lightcoral']
    algo1_servers_up = [row['servers_up_avg'] for row in algo1_data]
    algo2_servers_up = [row['servers_up_avg'] for row in algo2_data]
    algo1_rtt = [row['avg_rtt_ms'] for row in algo1_data]
    algo2_rtt = [row['avg_rtt_ms'] for row in algo2_data]
    algo1_health = [row['total_health_checks'] for row in algo1_data]
    algo2_health = [row['total_health_checks'] for row in algo2_data]
    algo1_failures = [row['servers_down_avg'] for row in algo1_data]
    algo2_failures = [row['servers_down_avg'] for row in algo2_data]
    bars1 = ax1.bar([x - width/2 for x in x_pos], algo1_servers_up, width,
                   label=algorithms[0].upper(), color=colors[0], alpha=0.8)
    bars2 = ax1.bar([x + width/2 for x in x_pos], algo2_servers_up, width,
                   label=algorithms[1].upper(), color=colors[1], alpha=0.8)
    ax1.set_xlabel('Number of Clients')
    ax1.set_ylabel('Average Servers UP (out of 4)')
    ax1.set_title('Server Availability Comparison')
    ax1.set_xticks(x_pos)
    ax1.set_xticklabels(client_counts)
    ax1.legend()
    ax1.grid(True, alpha=0.3, axis='y')
    ax1.set_ylim(0, 4.2)
    ax2.bar([x - width/2 for x in x_pos], algo1_rtt, width,
           label=algorithms[0].upper(), color=colors[0], alpha=0.8)
    ax2.bar([x + width/2 for x in x_pos], algo2_rtt, width,
           label=algorithms[1].upper(), color=colors[1], alpha=0.8)
    ax2.set_xlabel('Number of Clients')
    ax2.set_ylabel('Average RTT (ms)')
    ax2.set_title('Response Time Comparison')
    ax2.set_xticks(x_pos)
    ax2.set_xticklabels(client_counts)
    ax2.legend()
    ax2.grid(True, alpha=0.3, axis='y')
    ax3.bar([x - width/2 for x in x_pos], algo1_health, width,
           label=algorithms[0].upper(), color=colors[0], alpha=0.8)
    ax3.bar([x + width/2 for x in x_pos], algo2_health, width,
           label=algorithms[1].upper(), color=colors[1], alpha=0.8)
    ax3.set_xlabel('Number of Clients')
    ax3.set_ylabel('Total Health Checks')
    ax3.set_title('Monitoring Activity Comparison')
    ax3.set_xticks(x_pos)
    ax3.set_xticklabels(client_counts)
    ax3.legend()
    ax3.grid(True, alpha=0.3, axis='y')
    ax4.bar([x - width/2 for x in x_pos], algo1_failures, width,
           label=algorithms[0].upper(), color=colors[0], alpha=0.8)
    ax4.bar([x + width/2 for x in x_pos], algo2_failures, width,
           label=algorithms[1].upper(), color=colors[1], alpha=0.8)
    ax4.set_xlabel('Number of Clients')
    ax4.set_ylabel('Average Servers DOWN (out of 4)')
    ax4.set_title('System Failures Comparison')
    ax4.set_xticks(x_pos)
    ax4.set_xticklabels(client_counts)
    ax4.legend()
    ax4.grid(True, alpha=0.3, axis='y')
    plt.tight_layout()
    output_file = os.path.join(output_dir, 'algorithm_comparison.png')
    plt.savefig(output_file, dpi=150, bbox_inches='tight')
    print(f"📊 Generated: {output_file}")
    plt.close()
def main():
    parser = argparse.ArgumentParser(description='Generate simple load balancer plots (matplotlib only)')
    parser.add_argument('--input', default='experiment_results', help='Input directory with results')
    parser.add_argument('--output', default='plots', help='Output directory for plots')
    args = parser.parse_args()
    os.makedirs(args.output, exist_ok=True)
    summary_file = os.path.join(args.input, 'summary.csv')
    if not os.path.exists(summary_file):
        print(f"❌ Error: {summary_file} not found")
        print(f"Run experiments first: ./scripts/run_experiments.sh")
        return 1
    print("📈 Simple Load Balancer Plot Generator (matplotlib only)")
    print("=" * 55)
    try:
        data = load_csv_data(summary_file)
        print(f"📊 Loaded {len(data)} experiment results")
        create_scaling_plot(data, args.output)
        create_comparison_plot(data, args.output)
        print(f"✅ Plots generated successfully!")
        print(f"📁 Check {args.output}/ for:")
        print(f"   • scaling_comparison.png")
        print(f"   • algorithm_comparison.png")
    except ImportError as e:
        print(f"❌ Missing dependency: {e}")
        print("Install matplotlib: pip3 install matplotlib")
        return 1
    except Exception as e:
        print(f"❌ Error: {e}")
        return 1
    return 0
if __name__ == "__main__":
    exit(main())