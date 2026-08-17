#!/usr/bin/env bash
set -euo pipefail

POLICY="rr"
QUANTUM=5
P_UNITS=4
WORKERS_LIST="1 2 4 8"
CLIENTS=16
DATASET="big.txt"           # passed to server via --file
OUTDIR="results/serversweep"
REPEATS=1
CONFIG="config.json"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --policy)   POLICY="$2"; shift 2;;
    --quantum)  QUANTUM="$2"; shift 2;;
    --p)        P_UNITS="$2"; shift 2;;
    --workers)  WORKERS_LIST="$2"; shift 2;;
    --clients)  CLIENTS="$2"; shift 2;;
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

# JSON helpers (Python; no jq dependency)
jget() { python3 - "$CONFIG" "$1" <<'PY'
import json,sys
cfg=json.load(open(sys.argv[1]))
k=sys.argv[2]
v=cfg.get(k)
print(v if not isinstance(v,bool) else (str(v).lower()))
PY
}
jset_int() { python3 - "$CONFIG" "$1" "$2" <<'PY'
import json,sys
p=sys.argv[1]; k=sys.argv[2]; v=int(sys.argv[3])
cfg=json.load(open(p))
cfg[k]=v
open(p,"w").write(json.dumps(cfg, indent=2))
PY
}

SERVER_IP="$(jget server_ip)";          : "${SERVER_IP:=127.0.0.1}"
SERVER_PORT="$(jget server_port)";      : "${SERVER_PORT:=9000}"
ORIG_THREADS="$(jget server_threads)";  : "${ORIG_THREADS:=4}"

graceful_stop () {
  local pid="$1"
  kill -INT "${pid}" 2>/dev/null || true
  for _ in $(seq 1 30); do
    if ! kill -0 "${pid}" 2>/dev/null; then return 0; fi
    sleep 0.1
  done
  kill "${pid}" 2>/dev/null || true
  sleep 0.2
  kill -9 "${pid}" 2>/dev/null || true
}

run_once () {
  local workers="$1"
  rm -f server_metrics.csv
  jset_int server_threads "${workers}"

  local srv_cmd="${SERVER_BIN} --sched ${POLICY} --file ${DATASET} --p ${P_UNITS}"
  if [[ "${POLICY}" == "rr" ]]; then srv_cmd="${srv_cmd} --quantum ${QUANTUM}"; fi

  echo "[server] ${srv_cmd}   (server_threads=${workers}, ${SERVER_IP}:${SERVER_PORT})"
  ${srv_cmd} > "logs/server_${POLICY}_p${P_UNITS}_w${workers}.log" 2>&1 &
  srv_pid=$!
  sleep 0.6

  echo "[clients] launching ${CLIENTS} → ${SERVER_IP}:${SERVER_PORT}"
  for ((i=1;i<=CLIENTS;i++)); do
    ${CLIENT_BIN} --host "${SERVER_IP}" --port "${SERVER_PORT}" --p ${P_UNITS} --put "${DATASET}" > "logs/client_put_${i}.log" 2>&1 &
  done
  wait

  sleep 0.5
  graceful_stop "${srv_pid}"

  local tag="workers${workers}_pol${POLICY}_p${P_UNITS}_ct${CLIENTS}"
  if [[ -f server_metrics.csv ]]; then
    mv server_metrics.csv "${OUTDIR}/${tag}.csv"
    echo "[saved] ${OUTDIR}/${tag}.csv (lines: $(wc -l < "${OUTDIR}/${tag}.csv"))"
  else
    echo "[warn] server_metrics.csv not found for workers=${workers}"
  fi
}

for W in ${WORKERS_LIST}; do
  for ((r=1;r<=REPEATS;r++)); do
    echo "=== workers=${W} (repeat ${r}/${REPEATS}) ==="
    run_once "${W}"
  done
done

# restore original threads
jset_int server_threads "${ORIG_THREADS}"
echo "Done. CSVs in ${OUTDIR}"
