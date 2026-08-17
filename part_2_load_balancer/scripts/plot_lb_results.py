#!/usr/bin/env python3
import pandas as pd
import matplotlib.pyplot as plt
import argparse
import os
from pathlib import Path
try:
    import seaborn as sns
    plt.style.use('seaborn-v0_8')
    sns.set_palette("husl")
    HAS_SEABORN = True
except ImportError:
    plt.style.use('ggplot')
    HAS_SEABORN = False
def load_experiment_data(results_dir):
    """Load experiment results from CSV"""
    summary_file = os.path.join(results_dir, 'summary.csv')
    if not os.path.exists(summary_file):
        raise FileNotFoundError(f"Summary file not found: {summary_file}")
    df = pd.read_csv(summary_file)
    print(f"📊 Loaded {len(df)} experiment results")
    print(f"Algorithms tested: {df['algorithm'].unique()}")
    print(f"Client counts tested: {sorted(df['clients'].unique())}")
    return df
def plot_algorithm_scaling(df, output_dir):
    """Plot performance metrics vs client count for each algorithm"""
    algorithms = df['algorithm'].unique()
    fig, axes = plt.subplots(2, 2, figsize=(15, 12))
    fig.suptitle('Load Balancer Performance: Algorithm Scaling Analysis', fontsize=16, fontweight='bold')
    ax1 = axes[0, 0]
    for algo in algorithms:
        algo_data = df[df['algorithm'] == algo]
        ax1.plot(algo_data['clients'], algo_data['servers_up_avg'],
                marker='o', linewidth=2.5, markersize=8, label=f'{algo.upper()}')
    ax1.set_xlabel('Number of Clients')
    ax1.set_ylabel('Average Servers UP (out of 4)')
    ax1.set_title('Server Availability vs Client Load')
    ax1.legend()
    ax1.grid(True, alpha=0.3)
    ax1.set_ylim(0, 4.2)
    ax2 = axes[0, 1]
    for algo in algorithms:
        algo_data = df[df['algorithm'] == algo]
        ax2.plot(algo_data['clients'], algo_data['avg_rtt_ms'],
                marker='s', linewidth=2.5, markersize=8, label=f'{algo.upper()}')
    ax2.set_xlabel('Number of Clients')
    ax2.set_ylabel('Average RTT (ms)')
    ax2.set_title('Response Time vs Client Load')
    ax2.legend()
    ax2.grid(True, alpha=0.3)
    ax3 = axes[1, 0]
    for algo in algorithms:
        algo_data = df[df['algorithm'] == algo]
        ax3.plot(algo_data['clients'], algo_data['total_health_checks'],
                marker='^', linewidth=2.5, markersize=8, label=f'{algo.upper()}')
    ax3.set_xlabel('Number of Clients')
    ax3.set_ylabel('Total Health Checks')
    ax3.set_title('System Monitoring Activity vs Client Load')
    ax3.legend()
    ax3.grid(True, alpha=0.3)
    ax4 = axes[1, 1]
    for algo in algorithms:
        algo_data = df[df['algorithm'] == algo]
        ax4.plot(algo_data['clients'], algo_data['servers_down_avg'],
                marker='D', linewidth=2.5, markersize=8, label=f'{algo.upper()}')
    ax4.set_xlabel('Number of Clients')
    ax4.set_ylabel('Average Servers DOWN (out of 4)')
    ax4.set_title('Server Failures vs Client Load')
    ax4.legend()
    ax4.grid(True, alpha=0.3)
    plt.tight_layout()
    output_file = os.path.join(output_dir, 'algorithm_scaling_comparison.png')
    plt.savefig(output_file, dpi=300, bbox_inches='tight')
    print(f"📈 Saved scaling comparison: {output_file}")
    plt.show()
def plot_algorithm_comparison(df, output_dir):
    """Plot direct comparison between algorithms for each client count"""
    client_counts = sorted(df['clients'].unique())
    fig, axes = plt.subplots(2, 2, figsize=(15, 12))
    fig.suptitle('Algorithm Comparison: WRR vs LC Performance', fontsize=16, fontweight='bold')
    wrr_data = df[df['algorithm'] == 'wrr'].sort_values('clients')
    lc_data = df[df['algorithm'] == 'lc'].sort_values('clients')
    x_pos = range(len(client_counts))
    width = 0.35
    ax1 = axes[0, 0]
    bars1 = ax1.bar([x - width/2 for x in x_pos], wrr_data['servers_up_avg'],
                   width, label='WRR', alpha=0.8, color='skyblue')
    bars2 = ax1.bar([x + width/2 for x in x_pos], lc_data['servers_up_avg'],
                   width, label='LC', alpha=0.8, color='lightcoral')
    ax1.set_xlabel('Number of Clients')
    ax1.set_ylabel('Average Servers UP (out of 4)')
    ax1.set_title('Server Availability: WRR vs LC')
    ax1.set_xticks(x_pos)
    ax1.set_xticklabels(client_counts)
    ax1.legend()
    ax1.grid(True, alpha=0.3, axis='y')
    ax1.set_ylim(0, 4.2)
    for bar in bars1 + bars2:
        height = bar.get_height()
        ax1.text(bar.get_x() + bar.get_width()/2., height + 0.05,
                f'{height:.1f}', ha='center', va='bottom', fontsize=9)
    ax2 = axes[0, 1]
    bars3 = ax2.bar([x - width/2 for x in x_pos], wrr_data['avg_rtt_ms'],
                   width, label='WRR', alpha=0.8, color='skyblue')
    bars4 = ax2.bar([x + width/2 for x in x_pos], lc_data['avg_rtt_ms'],
                   width, label='LC', alpha=0.8, color='lightcoral')
    ax2.set_xlabel('Number of Clients')
    ax2.set_ylabel('Average RTT (ms)')
    ax2.set_title('Response Time: WRR vs LC')
    ax2.set_xticks(x_pos)
    ax2.set_xticklabels(client_counts)
    ax2.legend()
    ax2.grid(True, alpha=0.3, axis='y')
    ax3 = axes[1, 0]
    bars5 = ax3.bar([x - width/2 for x in x_pos], wrr_data['total_health_checks'],
                   width, label='WRR', alpha=0.8, color='skyblue')
    bars6 = ax3.bar([x + width/2 for x in x_pos], lc_data['total_health_checks'],
                   width, label='LC', alpha=0.8, color='lightcoral')
    ax3.set_xlabel('Number of Clients')
    ax3.set_ylabel('Total Health Checks')
    ax3.set_title('Monitoring Activity: WRR vs LC')
    ax3.set_xticks(x_pos)
    ax3.set_xticklabels(client_counts)
    ax3.legend()
    ax3.grid(True, alpha=0.3, axis='y')
    ax4 = axes[1, 1]
    bars7 = ax4.bar([x - width/2 for x in x_pos], wrr_data['servers_down_avg'],
                   width, label='WRR', alpha=0.8, color='skyblue')
    bars8 = ax4.bar([x + width/2 for x in x_pos], lc_data['servers_down_avg'],
                   width, label='LC', alpha=0.8, color='lightcoral')
    ax4.set_xlabel('Number of Clients')
    ax4.set_ylabel('Average Servers DOWN (out of 4)')
    ax4.set_title('System Failures: WRR vs LC')
    ax4.set_xticks(x_pos)
    ax4.set_xticklabels(client_counts)
    ax4.legend()
    ax4.grid(True, alpha=0.3, axis='y')
    plt.tight_layout()
    output_file = os.path.join(output_dir, 'algorithm_direct_comparison.png')
    plt.savefig(output_file, dpi=300, bbox_inches='tight')
    print(f"📊 Saved algorithm comparison: {output_file}")
    plt.show()
def create_summary_report(df, output_dir):
    """Create a summary report of the experiments"""
    report_file = os.path.join(output_dir, 'experiment_summary.txt')
    with open(report_file, 'w') as f:
        f.write("Load Balancer Performance Experiment Summary\n")
        f.write("=" * 50 + "\n\n")
        f.write("Experiment Configuration:\n")
        f.write(f"- Algorithms tested: {', '.join(df['algorithm'].unique())}\n")
        f.write(f"- Client counts: {', '.join(map(str, sorted(df['clients'].unique())))}\n")
        f.write(f"- Total experiments: {len(df)}\n\n")
        f.write("Key Findings:\n")
        f.write("-" * 20 + "\n")
        best_availability = df.loc[df['servers_up_avg'].idxmax()]
        f.write(f"Best Server Availability: {best_availability['algorithm'].upper()} with {best_availability['clients']} clients ({best_availability['servers_up_avg']:.2f}/4 servers up)\n")
        best_response = df.loc[df['avg_rtt_ms'].idxmin()]
        f.write(f"Best Response Time: {best_response['algorithm'].upper()} with {best_response['clients']} clients ({best_response['avg_rtt_ms']:.1f}ms RTT)\n")
        most_stable = df.loc[df['servers_down_avg'].idxmin()]
        f.write(f"Most Stable: {most_stable['algorithm'].upper()} with {most_stable['clients']} clients ({most_stable['servers_down_avg']:.2f}/4 servers down)\n\n")
        f.write("Algorithm Performance Averages:\n")
        for algo in df['algorithm'].unique():
            algo_data = df[df['algorithm'] == algo]
            f.write(f"\n{algo.upper()}:\n")
            f.write(f"  - Avg Server Availability: {algo_data['servers_up_avg'].mean():.2f}/4\n")
            f.write(f"  - Avg Response Time: {algo_data['avg_rtt_ms'].mean():.1f}ms\n")
            f.write(f"  - Avg Server Failures: {algo_data['servers_down_avg'].mean():.2f}/4\n")
            f.write(f"  - Avg Health Checks: {algo_data['total_health_checks'].mean():.0f}\n")
        f.write(f"\nDetailed Results:\n")
        f.write("-" * 20 + "\n")
        f.write(df.to_string(index=False))
    print(f"📋 Saved summary report: {report_file}")
def main():
    parser = argparse.ArgumentParser(description='Plot load balancer experiment results')
    parser.add_argument('--input', default='experiment_results', help='Input directory with results')
    parser.add_argument('--output', default='plots', help='Output directory for plots')
    args = parser.parse_args()
    Path(args.output).mkdir(exist_ok=True)
    print("📈 Load Balancer Performance Analysis")
    print("=" * 40)
    try:
        df = load_experiment_data(args.input)
        plot_algorithm_scaling(df, args.output)
        plot_algorithm_comparison(df, args.output)
        create_summary_report(df, args.output)
        print(f"\n✅ Analysis complete! Check {args.output}/ for:")
        print("   • algorithm_scaling_comparison.png")
        print("   • algorithm_direct_comparison.png")
        print("   • experiment_summary.txt")
    except Exception as e:
        print(f"❌ Error: {e}")
        return 1
    return 0
if __name__ == "__main__":
    exit(main())