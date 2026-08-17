#!/usr/bin/env bash
set -euo pipefail

P_LIST="1 4 8 16"
POLICIES="fcfs sjf rr"
QUANTUM=5
DATASET="big.txt"
OUTDIR="results/ppolicy"
CLIENTS=16
REPEATS=1
CONFIG="config.json"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --p-list)   P_LIST="$2"; shift 2;;
    --policies) POLICIES="$2"; shift 2;;
    --quantum)  QUANTUM="$2"; shift 2;;
    --file)     DATASET="$2"; shift 2;;
    --clients)  CLIENTS="$2"; shift 2;;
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
[[ -f "${DATASET}"   ]]  || { echo "Missing dataset: ${DATASET}"; exit 1; }
[[ -f "${CONFIG}"    ]]  || { echo "Missing ${CONFIG}"; exit 1; }

jget() { python3 - "$CONFIG" "$1" <<'PY'
import json,sys
cfg=json.load(open(sys.argv[1])); print(cfg.get(sys.argv[2], ""))
PY
}

SERVER_IP="$(jget server_ip)";     : "${SERVER_IP:=127.0.0.1}"
SERVER_PORT="$(jget server_port)"; : "${SERVER_PORT:=9000}"

graceful_stop () {
  local pid="$1"
  kill -INT "${pid}" 2>/dev/null || true
  for _ in $(seq 1 30); do if ! kill -0 "${pid}" 2>/dev/null; then return 0; fi; sleep 0.1; done
  kill "${pid}" 2>/dev/null || true
  sleep 0.2
  kill -9 "${pid}" 2>/dev/null || true
}

run_once() {
  local policy="$1"; local p="$2"
  rm -f server_metrics.csv
  local srv_cmd="${SERVER_BIN} --sched ${policy} --file ${DATASET} --p ${p}"
  if [[ "${policy}" == "rr" ]]; then srv_cmd="${srv_cmd} --quantum ${QUANTUM}"; fi

  echo "[server] ${srv_cmd}   (${SERVER_IP}:${SERVER_PORT})"
  ${srv_cmd} > "logs/server_${policy}_p${p}.log" 2>&1 &
  srv_pid=$!
  sleep 0.6

  echo "[clients] launching ${CLIENTS} → ${SERVER_IP}:${SERVER_PORT}"
  for ((i=1;i<=CLIENTS;i++)); do
    ${CLIENT_BIN} --host "${SERVER_IP}" --port "${SERVER_PORT}" --p ${p} --put "${DATASET}" > "logs/client_put_${i}.log" 2>&1 &
  done
  wait

  sleep 0.5
  graceful_stop "${srv_pid}"

  local tag="policy_${policy}_p${p}_ct${CLIENTS}"
  if [[ -f server_metrics.csv ]]; then
    mv server_metrics.csv "${OUTDIR}/${tag}.csv"
    echo "[saved] ${OUTDIR}/${tag}.csv (lines: $(wc -l < "${OUTDIR}/${tag}.csv"))"
  else
    echo "[warn] server_metrics.csv not found for policy=${policy}, p=${p}"
  fi
}

for pol in ${POLICIES}; do
  for p in ${P_LIST}; do
    for ((r=1;r<=REPEATS;r++)); do
      echo "=== policy=${pol} p=${p} (repeat ${r}/${REPEATS}) ==="
      run_once "${pol}" "${p}"
    done
  done
done

echo "Done. CSVs in ${OUTDIR}"
