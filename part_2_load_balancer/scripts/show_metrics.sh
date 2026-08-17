#!/bin/bash
echo "📊 Load Balancer Metrics Dashboard"
echo "=================================="
echo ""
if [[ -f lb_metrics_summary.csv ]]; then
    echo "🔍 Enhanced Metrics Summary:"
    echo "----------------------------"
    python3 scripts/generate_metrics.py --health-csv health_logs.csv --request-log lb_requests.log --interval 5 --output current_metrics.csv
    echo ""
    echo "📈 Latest Server Status (last 3 intervals):"
    echo "--------------------------------------------"
    tail -n 4 current_metrics.csv | head -n 3
    echo ""
    echo "📊 Files Available:"
    echo "-------------------"
    ls -la *.csv *.log | grep -E "(health_logs|lb_health|lb_metrics|server_metrics)" | awk '{print "• " $9 " (" $5 " bytes)"}'
else
    echo "❌ No metrics found. Run the load balancer first:"
    echo "   ./scripts/newscript.sh wrr 4"
fi
echo ""
echo "💡 To analyze metrics manually:"
echo "   python3 scripts/generate_metrics.py --help"