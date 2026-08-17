#!/usr/bin/env bash
set -euo pipefail
POLICY="rr"
QUANTUM=5
P_UNITS=4
CLIENT_LIST="1 2 4 8"
DATASET="big.txt"
OUTDIR="results/clientsweep"
REPEATS=1
CONFIG="config.json"
LB_IP="127.0.0.1"
LB_PORT="8000"
SERVER_PORTS=("9001" "9002" "9003" "9004")
while [[ $
  case "$1" in
    --policy)   POLICY="$2"; shift 2;;
    --quantum)  QUANTUM="$2"; shift 2;;
    --p)        P_UNITS="$2"; shift 2;;
    --clients)  CLIENT_LIST="$2"; shift 2;;
    --file)     DATASET="$2"; shift 2;;
    --out)      OUTDIR="$2"; shift 2;;
    --repeats)  REPEATS="$2"; shift 2;;
    --config)   CONFIG="$2"; shift 2;;
    *) echo "Unknown arg: $1"; exit 1;;
  esac
done
mkdir -p "${OUTDIR}" logs
SERVER_BIN="./build/server/server"
CLIENT_BIN="./build/client/client"
[[ -x "${SERVER_BIN}" ]] || { echo "Missing ${SERVER_BIN}, build first"; exit 1; }
[[ -x "${CLIENT_BIN}" ]] || { echo "Missing ${CLIENT_BIN}, build first"; exit 1; }
[[ -f "${CONFIG}"    ]]  || { echo "Missing ${CONFIG}"; exit 1; }
[[ -f "${DATASET}"   ]]  || { echo "Missing dataset: ${DATASET}"; exit 1; }
run_once() {
  local clients="$1"
  rm -f server_metrics.csv
  local srv_cmd="${SERVER_BIN} --sched ${POLICY} --file ${DATASET} --p ${P_UNITS}"
  if [[ "${POLICY}" == "rr" ]]; then srv_cmd="${srv_cmd} --quantum ${QUANTUM}"; fi
  echo "[server] ${srv_cmd}   (${LB_IP}:${LB_PORT})"
  ${srv_cmd} > "logs/server_${POLICY}_p${P_UNITS}_ct${clients}.log" 2>&1 &
  srv_pid=$!
  sleep 0.6
  echo "[clients] launching ${clients} → ${LB_IP}:${LB_PORT}"
  for ((i=1;i<=clients;i++)); do
    ${CLIENT_BIN} --lb_ip "${LB_IP}" --lb_port "${LB_PORT}" --p ${P_UNITS} --put "${DATASET}" > "logs/client_put_${i}.log" 2>&1 &
  done
  wait
  sleep 0.5
  graceful_stop "${srv_pid}"
  local tag="ct${clients}_pol${POLICY}_p${P_UNITS}"
  if [[ -f server_metrics.csv ]]; then
    mv server_metrics.csv "${OUTDIR}/${tag}.csv"
    echo "[saved] ${OUTDIR}/${tag}.csv (lines: $(wc -l < "${OUTDIR}/${tag}.csv"))"
  else
    echo "[warn] server_metrics.csv not found for clients=${clients}"
  fi
}
graceful_stop() {
    local pid=$1
    echo "[server] stopping server with PID ${pid}..."
    kill -SIGTERM "${pid}"
    wait "${pid}"
    echo "[server] server stopped."
}
for C in ${CLIENT_LIST}; do
  for ((r=1;r<=REPEATS;r++)); do
    echo "=== clients=${C} (repeat ${r}/${REPEATS}) ==="
    run_once "${C}"
  done
done
echo "Done. CSVs in ${OUTDIR}"