#!/usr/bin/env python3
"""Ultra-fast batch test sweeper writing directly into SQLite test/stats.db.

- NO building, NO fixing — pure high-speed classification pass.
- Reads PENDING files from test/stats.db (version='1.5.0').
- Runs each file inside systemd-run --scope --slice=agy.slice with strict wall timeout.
- Classifies every failure with error_category + compact error_sig.
- Commits incrementally to test/stats.db so progress is never lost.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import datetime as dt
import os
import re
import sqlite3
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DB_PATH = ROOT / "test" / "stats.db"
BUN_BIN = ROOT / "build" / "debug" / "bun-debug"

LOCK = threading.Lock()
COUNTERS = {"total": 0, "done": 0, "PASS": 0, "FAIL": 0, "TIMEOUT": 0, "CRASH": 0, "FROZEN_DEP": 0}


def ensure_columns(conn: sqlite3.Connection) -> None:
    cols = {r[1] for r in conn.execute("PRAGMA table_info(test_files)").fetchall()}
    if "error_category" not in cols:
        conn.execute("ALTER TABLE test_files ADD COLUMN error_category TEXT NOT NULL DEFAULT ''")
    if "error_sig" not in cols:
        conn.execute("ALTER TABLE test_files ADD COLUMN error_sig TEXT NOT NULL DEFAULT ''")
    conn.commit()


def classify_failure(rc: int, out: str) -> tuple[str, str, str]:
    """Return (status, error_category, error_sig)."""
    if rc == 124:
        m = re.search(r'\(fail\)\s+([^\n]{1,100})', out)
        sig = f"timeout_after_fail: {m.group(1).strip()}" if m else "wall_timeout"
        return "TIMEOUT", "TIMEOUT", sig[:200]

    # Missing npm package / internal test module / internal-for-testing export
    m = re.search(r"Cannot find (?:package|module) '([^']+)'", out)
    if m:
        pkg = m.group(1)
        if pkg.startswith("internal/test/") or "node_modules" in pkg or not pkg.startswith(("./", "../", "/")):
            return "FROZEN_DEP", "MISSING_DEP", f"missing:{pkg}"[:200]

    m = re.search(r"Export named '([^']+)' not found in module 'bun:internal-for-testing'", out)
    if m:
        return "FROZEN_DEP", "MISSING_INTERNAL_EXPORT", f"internal-for-testing:{m.group(1)}"[:200]

    # Crashes / panics / asserts
    if "AddressSanitizer:" in out or rc == 139:
        m = re.search(r"AddressSanitizer:\s*([^\n]{1,120})", out)
        sig = m.group(1).strip() if m else f"SEGV rc={rc}"
        return "CRASH", "CRASH_ASAN", sig[:200]

    if "UndefinedBehaviorSanitizer:" in out:
        m = re.search(r"runtime error:\s*([^\n]{1,120})", out)
        sig = m.group(1).strip() if m else "UBSan"
        return "CRASH", "CRASH_UBSAN", sig[:200]

    if "ASSERTION FAILED:" in out or rc == 134:
        m = re.search(r"ASSERTION FAILED:\s*([^\n]{1,120})", out)
        sig = m.group(1).strip() if m else f"ABORT rc={rc}"
        return "CRASH", "CRASH_ASSERT", sig[:200]

    if "panic:" in out or rc == 132:
        m = re.search(r"panic:\s*([^\n]{1,120})", out)
        sig = m.group(1).strip() if m else f"SIGILL rc={rc}"
        return "CRASH", "CRASH_PANIC", sig[:200]

    # Common JS/runtime error categories
    m = re.search(r"SyntaxError:\s*([^\n]{1,120})", out)
    if m:
        return "FAIL", "ERR_SYNTAX", m.group(1).strip()[:200]

    m = re.search(r"TypeError:\s*([^\n]{1,120})", out)
    if m:
        return "FAIL", "ERR_TYPE", m.group(1).strip()[:200]

    m = re.search(r"ReferenceError:\s*([^\n]{1,120})", out)
    if m:
        return "FAIL", "ERR_REF", m.group(1).strip()[:200]

    if "timed out after" in out:
        m = re.search(r"\(fail\)\s+([^\n]{1,120})", out)
        sig = m.group(1).strip() if m else "test_timeout"
        return "TIMEOUT", "TEST_TIMEOUT", sig[:200]

    m = re.search(r"code:\s*\"([A-Z0-9_]+)\"", out)
    if m:
        return "FAIL", "ERR_CODE", f"code:{m.group(1)}"[:200]

    if "expect(received)" in out or "AssertionError" in out or "Expected:" in out:
        m = re.search(r"\(fail\)\s+([^\n]{1,120})", out)
        sig = m.group(1).strip() if m else "assertion_mismatch"
        return "FAIL", "ERR_ASSERTION", sig[:200]

    m = re.search(r"error:\s*([^\n]{1,120})", out)
    if m:
        return "FAIL", "ERR_OTHER", m.group(1).strip()[:200]

    return "FAIL", "OTHER_FAIL", f"rc={rc}"


def parse_counts(out: str) -> tuple[int, int, int, int]:
    p = f = sk = td = 0
    m = re.search(r'^\s*(\d+)\s+pass\b', out, re.M)
    if m: p = int(m.group(1))
    m = re.search(r'^\s*(\d+)\s+fail\b', out, re.M)
    if m: f = int(m.group(1))
    m = re.search(r'^\s*(\d+)\s+skip\b', out, re.M)
    if m: sk = int(m.group(1))
    m = re.search(r'^\s*(\d+)\s+todo\b', out, re.M)
    if m: td = int(m.group(1))
    return p, f, sk, td


def run_one(path: str, wall_timeout: int, test_timeout: int, worker_id: int) -> tuple:
    t0 = time.monotonic()
    unit = f"bun-sw-{os.getpid()}-{worker_id}-{int(t0 * 1000) % 100000}"
    cmd = [
        "systemd-run", "--scope", "--slice=agy.slice", f"--unit={unit}",
        "-p", "MemoryMax=12G", "-p", "MemorySwapMax=0", "-p", "TasksMax=512",
        "timeout", "--foreground", "-k", "2", str(wall_timeout),
        "env", "BUN_DEBUG_QUIET_LOGS=1",
        str(BUN_BIN), "test", path,
        f"--timeout={test_timeout}", "--max-concurrency=1",
    ]
    try:
        res = subprocess.run(
            cmd,
            cwd=ROOT,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
            timeout=wall_timeout + 8,
        )
        rc = res.returncode
        out = res.stdout or ""
    except subprocess.TimeoutExpired as e:
        rc = 124
        out = (e.stdout or "") if isinstance(e.stdout, str) else ""
    finally:
        subprocess.run(["systemctl", "stop", f"{unit}.scope"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    elapsed_ms = int((time.monotonic() - t0) * 1000)
    p, f, sk, td = parse_counts(out)
    # Count inline pass lines if timed out
    if rc == 124 and p == 0:
        p = len(re.findall(r'^\(pass\)', out, re.M))
    if rc == 124 and f == 0:
        f = len(re.findall(r'^\(fail\)', out, re.M))

    if rc == 0 and f == 0 and "error" not in re.findall(r'^\s*\d+\s+(error)s?\b', out, re.M):
        status, cat, sig = "PASS", "", ""
    else:
        status, cat, sig = classify_failure(rc, out)

    return (path, status, p, f, sk, td, elapsed_ms, cat, sig)


def main() -> int:
    global BUN_BIN
    ap = argparse.ArgumentParser()
    ap.add_argument("--prefix", action="append", default=[], help="Path prefix filter (repeatable)")
    ap.add_argument("--shard", default="", help="Optional shard i/n (e.g. 0/3, 1/3, 2/3)")
    ap.add_argument("--status", default="PENDING", help="Target status to sweep (default PENDING)")
    ap.add_argument("--limit", type=int, default=0, help="Max files to sweep (0 = all)")
    ap.add_argument("--workers", type=int, default=1, help="Concurrent workers per process")
    ap.add_argument("--wall-timeout", type=int, default=12, help="Per-file wall timeout in seconds")
    ap.add_argument("--test-timeout", type=int, default=4000, help="Per-test timeout in ms")
    ap.add_argument("--bin", default=str(BUN_BIN), help="Path to bun binary (default build/debug/bun-debug)")
    ap.add_argument("--order", choices=["path", "dir"], default="path")
    args = ap.parse_args()
    BUN_BIN = Path(args.bin) if Path(args.bin).is_absolute() else (ROOT / args.bin)

    conn = sqlite3.connect(DB_PATH, timeout=60.0)
    conn.execute("PRAGMA journal_mode = WAL")
    conn.execute("PRAGMA busy_timeout = 60000")
    ensure_columns(conn)

    q = "SELECT path FROM test_files WHERE version='1.5.0' AND status=?"
    params: list = [args.status]
    if args.prefix:
        ors = " OR ".join("path LIKE ?" for _ in args.prefix)
        q += f" AND ({ors})"
        params.extend(f"{px}%" for px in args.prefix)
    q += " ORDER BY path ASC"
    if args.limit > 0:
        q += f" LIMIT {args.limit}"

    paths = [r[0] for r in conn.execute(q, params).fetchall()]
    paths = [p for p in paths if (ROOT / p).is_file()]
    if args.shard:
        idx_s, total_s = args.shard.split("/")
        idx_i, total_i = int(idx_s), int(total_s)
        paths = [p for i, p in enumerate(paths) if i % total_i == idx_i]
    COUNTERS["total"] = len(paths)
    print(f"[fast_sweep] shard={args.shard or 'all'} starting {len(paths)} files (workers={args.workers}, wall={args.wall_timeout}s)", flush=True)

    t_start = time.monotonic()
    pending_writes = []

    def flush(force=False):
        if not pending_writes:
            return
        if not force and len(pending_writes) < 20:
            return
        now = dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
        conn.executemany("""
            UPDATE test_files
            SET status=?, pass_count=?, fail_count=?, skip_count=?, todo_count=?,
                elapsed_ms=?, error_category=?, error_sig=?,
                frozen_reason=CASE WHEN ?='FROZEN_DEP' THEN ? ELSE frozen_reason END,
                updated_at=?
            WHERE version='1.5.0' AND path=?
        """, [
            (st, p, f, sk, td, ems, cat, sig, st, sig, now, path)
            for (path, st, p, f, sk, td, ems, cat, sig) in pending_writes
        ])
        conn.commit()
        pending_writes.clear()

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as ex:
        futs = {
            ex.submit(run_one, p, args.wall_timeout, args.test_timeout, i % args.workers): p
            for i, p in enumerate(paths)
        }
        for fut in concurrent.futures.as_completed(futs):
            res = fut.result()
            path, st, p, f, sk, td, ems, cat, sig = res
            with LOCK:
                COUNTERS["done"] += 1
                COUNTERS[st] = COUNTERS.get(st, 0) + 1
                pending_writes.append(res)
                done = COUNTERS["done"]
                if done % 25 == 0 or done == COUNTERS["total"]:
                    elapsed = time.monotonic() - t_start
                    rate = done / elapsed if elapsed > 0 else 0
                    print(
                        f"[{done}/{COUNTERS['total']}] "
                        f"PASS={COUNTERS['PASS']} FAIL={COUNTERS['FAIL']} "
                        f"TIMEOUT={COUNTERS['TIMEOUT']} CRASH={COUNTERS['CRASH']} "
                        f"FROZEN={COUNTERS['FROZEN_DEP']} ({rate:.2f} f/s, {elapsed:.0f}s)",
                        flush=True,
                    )
                    flush(force=True)
                else:
                    flush(force=False)

    flush(force=True)
    elapsed = time.monotonic() - t_start
    print(f"[fast_sweep] DONE in {elapsed:.1f}s: {COUNTERS}", flush=True)
    print("\n[stats.db v1.5.0 summary]")
    for r in conn.execute("SELECT status, COUNT(*) FROM test_files WHERE version='1.5.0' GROUP BY status ORDER BY COUNT(*) DESC").fetchall():
        print(f"  {r[0]}: {r[1]}")
    print("\n[error_category breakdown]")
    for r in conn.execute("SELECT error_category, COUNT(*) FROM test_files WHERE version='1.5.0' AND error_category!='' GROUP BY error_category ORDER BY COUNT(*) DESC").fetchall():
        print(f"  {r[0]}: {r[1]}")
    conn.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
