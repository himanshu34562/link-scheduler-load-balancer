#!/usr/bin/env python3
import argparse, os, sys, csv, re, math
from typing import List

try:
    import pandas as pd
except Exception:
    pd = None

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


# ---------- IO ----------
def find_csvs(inputs: List[str]) -> List[str]:
    out = []
    for p in inputs:
        if os.path.isdir(p):
            for fn in sorted(os.listdir(p)):
                if fn.lower().endswith(".csv"):
                    out.append(os.path.join(p, fn))
        else:
            out.append(p)
    # Fallback: if nothing found or all header-only later, we'll also try ./server_metrics.csv
    return out

def csv_rowcount(path: str) -> int:
    try:
        with open(path, "r", newline="") as f:
            return sum(1 for _ in f)
    except Exception:
        return 0

def load_df(path: str):
    # header-only protection
    if csv_rowcount(path) <= 1:
        raise ValueError("header-only CSV")
    if pd is not None:
        return pd.read_csv(path)
    rows = []
    with open(path, newline='') as f:
        for row in csv.DictReader(f):
            rows.append(row)
    if not rows:
        raise ValueError("no data rows")
    return rows

def list_columns(obj):
    if pd is not None and hasattr(obj, "columns"):
        return [str(c) for c in obj.columns]
    return list(obj[0].keys()) if obj else []

def has_col(obj, name):
    if pd is not None and hasattr(obj, "columns"):
        return name in obj.columns
    return bool(obj) and name in obj[0]

def get_col(obj, name):
    if pd is not None:
        return obj[name].to_numpy(dtype=float)
    vals = []
    for r in obj:
        v = r.get(name, "")
        try: vals.append(float(v))
        except: vals.append(float("nan"))
    return vals


# ---------- Flexible detectors ----------
def find_first(cols, candidates):
    cand = [c.lower() for c in candidates]
    for c in cols:
        cl = c.lower()
        for k in cand:
            if cl == k:
                return c
    # regex fallback
    for c in cols:
        cl = c.lower()
        for k in cand:
            if re.search(rf"\b{k}\b", cl):
                return c
    return None

ARRIVAL_CANDS = ["arrival_ms", "arrival", "t_arrival", "arrival_ts", "request_arrival"]
START_CANDS   = ["start_ms", "start", "t_start", "service_start", "dispatch"]
FINISH_CANDS  = ["finish_ms", "finish", "t_finish", "end", "end_ms", "service_end", "completion"]

WAIT_CANDS    = ["wait_ms", "wait", "w", "W"]
RESP_CANDS    = ["response_ms", "response", "resp", "r", "R"]
THR_CANDS     = ["throughput", "rps", "req_per_sec"]

def detect_core_cols(obj):
    cols = list_columns(obj)
    arr = find_first(cols, ARRIVAL_CANDS)
    sta = find_first(cols, START_CANDS)
    fin = find_first(cols, FINISH_CANDS)
    w   = find_first(cols, WAIT_CANDS)
    r   = find_first(cols, RESP_CANDS)
    t   = find_first(cols, THR_CANDS)
    return arr, sta, fin, w, r, t


# ---------- Aggregation ----------
def aggregate(obj, path_msg=""):
    import numpy as np
    arr_c, sta_c, fin_c, wait_c, resp_c, thr_c = detect_core_cols(obj)

    if wait_c is not None:
        wait = get_col(obj, wait_c)
    else:
        wait = None

    if resp_c is not None:
        resp = get_col(obj, resp_c)
    else:
        resp = None

    # compute from timestamps if necessary
    if wait is None or resp is None:
        if arr_c is not None and fin_c is not None:
            arr = get_col(obj, arr_c)
            fin = get_col(obj, fin_c)
            if resp is None:
                resp = fin - arr
            if wait is None:
                if sta_c is not None:
                    sta = get_col(obj, sta_c)
                    wait = sta - arr
                else:
                    wait = resp * 0.0
        else:
            pass

    if wait is None and resp is None:
        raise ValueError("no wait/response columns or timestamps available")

    if resp is None:
        resp = [math.nan] * len(wait)
    if wait is None:
        wait = [math.nan] * len(resp)

    # throughput
    if thr_c is not None:
        import numpy as np
        thr_vals = get_col(obj, thr_c)
        thr = float(np.nanmean(thr_vals))
    else:
        if arr_c is not None and fin_c is not None:
            import numpy as np
            arr = get_col(obj, arr_c)
            fin = get_col(obj, fin_c)
            dur_ms = float(np.nanmax(fin) - np.nanmin(arr)) if len(arr) else float("nan")
            thr = (len(arr) / (dur_ms / 1000.0)) if (dur_ms and dur_ms > 0) else 0.0
        else:
            thr = 0.0

    def nmean(x):
        import numpy as np
        return float(np.nanmean(x)) if len(x) else float("nan")
    def nmedian(x):
        import numpy as np
        return float(np.nanmedian(x)) if len(x) else float("nan")

    return {
        "count": max(len(wait), len(resp)),
        "mean_wait": nmean(wait),
        "median_wait": nmedian(wait),
        "mean_resp": nmean(resp),
        "median_resp": nmedian(resp),
        "throughput": float(thr),
    }


# ---------- plotting ----------
def barplot(labels, values, title, ylabel, outpng):
    plt.figure()
    x = range(len(values))
    plt.bar(x, values)
    plt.xticks(list(x), labels, rotation=45, ha="right")
    plt.title(title)
    plt.ylabel(ylabel)
    plt.tight_layout()
    plt.savefig(outpng, dpi=150)
    plt.close()


# ---------- main ----------
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--in", dest="inputs", nargs="+", required=True)
    ap.add_argument("--out", dest="outdir", required=True)
    args = ap.parse_args()

    csvs = find_csvs(args.inputs)

    # Try normal inputs
    candidates = list(csvs)

    # If everything looks header-only later, also try the root server_metrics.csv
    root_metrics = "server_metrics.csv"
    if os.path.exists(root_metrics):
        candidates.append(root_metrics)

    if not candidates:
        print("No CSVs found.", file=sys.stderr)
        sys.exit(1)

    os.makedirs(args.outdir, exist_ok=True)

    labels, mean_r, med_r, mean_w, med_w, thr = [], [], [], [], [], []
    rows = []

    # Helpful print
    print("Considering CSVs:")
    for c in candidates:
        print(" -", c, "(rows:", csv_rowcount(c), ")")

    for path in candidates:
        try:
            df = load_df(path)
            agg = aggregate(df, path_msg=path)
        except Exception as e:
            print(f"[skip] {path}: {e}", file=sys.stderr)
            continue

        label = os.path.splitext(os.path.basename(path))[0]
        labels.append(label)
        mean_r.append(agg["mean_resp"]); med_r.append(agg["median_resp"])
        mean_w.append(agg["mean_wait"]); med_w.append(agg["median_wait"])
        thr.append(agg["throughput"])
        rows.append({"run": label, **agg})

    if not rows:
        print("No valid CSVs after parsing; headers likely present but no rows. Check your server_metrics.csv contents.", file=sys.stderr)
        sys.exit(2)

    # summary
    if pd is not None:
        pd.DataFrame(rows).to_csv(os.path.join(args.outdir, "summary.csv"), index=False)
    else:
        with open(os.path.join(args.outdir, "summary.csv"), "w", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
            writer.writeheader(); writer.writerows(rows)

    # plots
    barplot(labels, mean_r, "Mean response time", "ms", os.path.join(args.outdir, "mean_response_ms.png"))
    barplot(labels, med_r,  "Median response time","ms", os.path.join(args.outdir, "median_response_ms.png"))
    barplot(labels, mean_w, "Mean wait time",      "ms", os.path.join(args.outdir, "mean_wait_ms.png"))
    barplot(labels, med_w,  "Median wait time",    "ms", os.path.join(args.outdir, "median_wait_ms.png"))
    barplot(labels, thr,    "Throughput",          "req/s", os.path.join(args.outdir, "throughput_rps.png"))

    print(f"Plots + summary saved in: {args.outdir}")

if __name__ == "__main__":
    main()
