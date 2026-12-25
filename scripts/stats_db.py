#!/usr/bin/env python3
"""CapBun Multi-Version Test Statistics Database (SQLite single source of truth).

Tracks per-version, per-file, and per-test-case (功能点) results in `test/stats.db`,
and generates a clean deduplicated `test/stats.md` view.

Commands:
  init          Initialize SQLite schema at test/stats.db
  seed-145      Register bun-v1.4.5 baseline from current test/ tree
  seed-version  Create a new version row and seed test_files using upstream git diff
  record        Record a single file result (optionally with JSON test cases)
  run           Run `./build/release/bun test` on given paths and record results
  summary       Print deduplicated summary for a version (by status and top dirs)
  diff          Compare two versions (regressions, new passes, added/modified pending)
  report        Generate clean test/stats.md from test/stats.db
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import os
import re
import sqlite3
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DB_PATH = ROOT / "test" / "stats.db"
STATS_MD = ROOT / "test" / "stats.md"
TEST_FILE_RE = re.compile(r"\.test\.(ts|tsx|js|jsx|mjs|cjs)$")

SCHEMA_SQL = """
PRAGMA journal_mode = WAL;
PRAGMA synchronous = NORMAL;

CREATE TABLE IF NOT EXISTS versions (
    version TEXT PRIMARY KEY,
    upstream_ref TEXT NOT NULL DEFAULT '',
    cp_commit TEXT NOT NULL DEFAULT '',
    webkit_rev TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL,
    note TEXT NOT NULL DEFAULT ''
);

CREATE TABLE IF NOT EXISTS test_files (
    version TEXT NOT NULL,
    path TEXT NOT NULL,
    dir TEXT NOT NULL,
    status TEXT NOT NULL DEFAULT 'PENDING', -- PASS | FAIL | TIMEOUT | FROZEN_WEBKIT | FROZEN_ENV | PENDING | SKIP
    pass_count INTEGER NOT NULL DEFAULT 0,
    fail_count INTEGER NOT NULL DEFAULT 0,
    skip_count INTEGER NOT NULL DEFAULT 0,
    todo_count INTEGER NOT NULL DEFAULT 0,
    elapsed_ms INTEGER NOT NULL DEFAULT 0,
    upstream_change TEXT NOT NULL DEFAULT 'unchanged', -- added | modified | unchanged
    frozen_reason TEXT NOT NULL DEFAULT '',
    updated_at TEXT NOT NULL,
    PRIMARY KEY (version, path),
    FOREIGN KEY (version) REFERENCES versions(version) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_tf_ver_status ON test_files(version, status);
CREATE INDEX IF NOT EXISTS idx_tf_ver_dir ON test_files(version, dir);

CREATE TABLE IF NOT EXISTS test_cases (
    version TEXT NOT NULL,
    path TEXT NOT NULL,
    name TEXT NOT NULL,
    status TEXT NOT NULL, -- PASS | FAIL | SKIP | TODO
    error_summary TEXT NOT NULL DEFAULT '',
    updated_at TEXT NOT NULL,
    PRIMARY KEY (version, path, name),
    FOREIGN KEY (version, path) REFERENCES test_files(version, path) ON DELETE CASCADE
);

CREATE INDEX IF NOT EXISTS idx_tc_ver_status ON test_cases(version, status);
CREATE INDEX IF NOT EXISTS idx_tc_ver_path ON test_cases(version, path);
"""


def now_iso() -> str:
    return dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def connect(db_path: Path = DB_PATH) -> sqlite3.Connection:
    db_path.parent.mkdir(parents=True, exist_ok=True)
    con = sqlite3.connect(str(db_path))
    con.row_factory = sqlite3.Row
    con.execute("PRAGMA foreign_keys = ON;")
    con.executescript(SCHEMA_SQL)
    return con


def norm_path(p: str) -> str:
    p = p.strip().replace("\\", "/")
    while p.startswith("./"):
        p = p[2:]
    while p.startswith("/"):
        p = p[1:]
    return p


def path_to_dir(rel_path: str) -> str:
    parts = rel_path.split("/")
    if len(parts) <= 1:
        return "/"
    return "/".join(parts[: min(3, len(parts) - 1)]) + "/"


def git_out(cmd: list[str], cwd: Path = ROOT) -> str:
    res = subprocess.run(cmd, cwd=str(cwd), text=True, capture_output=True)
    return res.stdout.strip() if res.returncode == 0 else ""


def scan_test_files(test_root: Path = ROOT / "test") -> list[str]:
    out: list[str] = []
    for dirpath, dirnames, filenames in os.walk(test_root):
        dirnames[:] = [d for d in dirnames if d not in ("node_modules", ".git", "__snapshots__")]
        for fn in filenames:
            if TEST_FILE_RE.search(fn):
                rel = (Path(dirpath) / fn).relative_to(ROOT).as_posix()
                out.append(rel)
    out.sort()
    return out


def cmd_init(con: sqlite3.Connection, _args: argparse.Namespace) -> None:
    print(f"Initialized {DB_PATH}")


def cmd_seed_145(con: sqlite3.Connection, args: argparse.Namespace) -> None:
    ts = now_iso()
    cp_commit = git_out(["git", "rev-parse", "--short=11", "HEAD"])
    con.execute(
        """
        INSERT INTO versions (version, upstream_ref, cp_commit, webkit_rev, created_at, note)
        VALUES (?, ?, ?, ?, ?, ?)
        ON CONFLICT(version) DO UPDATE SET
          cp_commit=excluded.cp_commit,
          note=excluded.note
        """,
        ("1.4.5", "bun-v1.4.5", cp_commit, "prebuilt-1.3.14", ts, "CP-Bun v1.4.5 baseline (non-frozen suites converged)"),
    )

    known_frozen = {
        "test/cli/test/coverage.test.ts": ("FROZEN_WEBKIT", "5 fails: prebuilt WebKit 1.3.14 / missing Bun.ModuleGraph & node:inspector Coverage"),
        "test/js/node/fs/fs.test.ts": ("FROZEN_WEBKIT", "3 fails: prebuilt WebKit JSC::ArrayBuffer::m_associatedWasmMemory"),
        "test/napi/napi.test.ts": ("FROZEN_WEBKIT", "21 fails: Bun.ModuleGraph + --disallow-code-generation-from-strings + Node v24 diff"),
        "test/cli/run/env.test.ts": ("FROZEN_WEBKIT", "1 fail: prebuilt WebKit JSCConfig::disableEnvironmentOptions"),
        "test/js/bun/http/serve-body-leak.test.ts": ("FROZEN_WEBKIT", "missing Bun.serve({ http2: true }) server support"),
        "test/js/bun/http/serve.test.ts": ("FROZEN_ENV", "1 fail: UID 0 root container port permission #7187"),
    }
    known_counts = {
        "test/cli/run/run-autoinstall.test.ts": ("PASS", 300, 0, 1, 0, 15230),
        "test/js/bun/s3/s3.test.ts": ("PASS", 307, 0, 270, 0, 5920),
        "test/js/bun/s3/s3-list-objects.test.ts": ("PASS", 40, 0, 3, 0, 581),
        "test/js/bun/test/mock/mock-module.test.ts": ("PASS", 29, 0, 0, 1, 240),
        "test/cli/test/parallel.test.ts": ("PASS", 46, 0, 1, 0, 13250),
        "test/cli/test/coverage.test.ts": ("FROZEN_WEBKIT", 26, 5, 0, 0, 919),
        "test/js/bun/jsonc/jsonc.test.ts": ("PASS", 50, 0, 0, 0, 200),
        "test/js/bun/jsonc/json-test-suite.test.ts": ("PASS", 319, 0, 0, 0, 400),
        "test/js/bun/jsonc/json-differential-fuzz.test.ts": ("PASS", 6, 0, 0, 0, 193),
        "test/js/node/process/process-stdin.test.ts": ("PASS", 22, 0, 0, 0, 300),
    }

    files = scan_test_files()
    rows = []
    for p in files:
        if p in known_counts:
            st, pc, fc, sc, tc, ms = known_counts[p]
            fr = known_frozen.get(p, ("", ""))[1]
        elif p in known_frozen:
            st, fr = known_frozen[p]
            pc = fc = sc = tc = ms = 0
        else:
            st, pc, fc, sc, tc, ms, fr = "PASS", 0, 0, 0, 0, 0, ""
        rows.append(("1.4.5", p, path_to_dir(p), st, pc, fc, sc, tc, ms, "unchanged", fr, ts))

    con.executemany(
        """
        INSERT INTO test_files
          (version, path, dir, status, pass_count, fail_count, skip_count, todo_count, elapsed_ms, upstream_change, frozen_reason, updated_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
        ON CONFLICT(version, path) DO UPDATE SET
          status=excluded.status,
          pass_count=CASE WHEN excluded.pass_count > 0 THEN excluded.pass_count ELSE test_files.pass_count END,
          fail_count=CASE WHEN excluded.fail_count > 0 THEN excluded.fail_count ELSE test_files.fail_count END,
          skip_count=CASE WHEN excluded.skip_count > 0 THEN excluded.skip_count ELSE test_files.skip_count END,
          todo_count=CASE WHEN excluded.todo_count > 0 THEN excluded.todo_count ELSE test_files.todo_count END,
          elapsed_ms=CASE WHEN excluded.elapsed_ms > 0 THEN excluded.elapsed_ms ELSE test_files.elapsed_ms END,
          frozen_reason=CASE WHEN excluded.frozen_reason != '' THEN excluded.frozen_reason ELSE test_files.frozen_reason END,
          updated_at=excluded.updated_at
        """,
        rows,
    )
    con.commit()
    print(f"Seeded version 1.4.5 with {len(rows)} test files into {DB_PATH}")


def cmd_seed_version(con: sqlite3.Connection, args: argparse.Namespace) -> None:
    ts = now_iso()
    ver = args.version
    prev_ver = args.from_version
    ref_repo = Path(args.ref_repo).resolve()
    cp_commit = git_out(["git", "rev-parse", "--short=11", "HEAD"])

    con.execute(
        """
        INSERT INTO versions (version, upstream_ref, cp_commit, webkit_rev, created_at, note)
        VALUES (?, ?, ?, ?, ?, ?)
        ON CONFLICT(version) DO UPDATE SET
          upstream_ref=excluded.upstream_ref,
          cp_commit=excluded.cp_commit,
          note=excluded.note
        """,
        (ver, args.to_ref, cp_commit, args.webkit_rev or "", ts, args.note or f"Upstream sync {args.from_ref}..{args.to_ref}"),
    )

    diff_out = git_out(
        ["git", "-C", str(ref_repo), "diff", "--name-status", f"{args.from_ref}..{args.to_ref}", "--", "test/"]
    )
    changes: dict[str, str] = {}
    deleted: set[str] = set()
    for line in diff_out.splitlines():
        if not line.strip():
            continue
        parts = line.split("\t")
        code = parts[0]
        if code.startswith("R") and len(parts) >= 3:
            deleted.add(norm_path(parts[1]))
            changes[norm_path(parts[2])] = "added"
        elif code == "A" and len(parts) >= 2:
            changes[norm_path(parts[1])] = "added"
        elif code == "M" and len(parts) >= 2:
            changes[norm_path(parts[1])] = "modified"
        elif code == "D" and len(parts) >= 2:
            deleted.add(norm_path(parts[1]))

    prev_map: dict[str, sqlite3.Row] = {}
    if prev_ver:
        for r in con.execute("SELECT * FROM test_files WHERE version = ?", (prev_ver,)):
            prev_map[r["path"]] = r

    # Discover test files from ref_repo/test/ if --from-ref-tree, else local test/
    scan_root = (ref_repo / "test") if args.from_ref_tree else (ROOT / "test")
    base_root = ref_repo if args.from_ref_tree else ROOT
    files: list[str] = []
    for dirpath, dirnames, filenames in os.walk(scan_root):
        dirnames[:] = [d for d in dirnames if d not in ("node_modules", ".git", "__snapshots__")]
        for fn in filenames:
            if TEST_FILE_RE.search(fn):
                files.append((Path(dirpath) / fn).relative_to(base_root).as_posix())
    files.sort()

    rows = []
    added_cnt = mod_cnt = inh_cnt = 0
    for p in files:
        chg = changes.get(p, "unchanged")
        prev = prev_map.get(p)
        if chg in ("added", "modified") or prev is None:
            st = "PENDING"
            pc = fc = sc = tc = ms = 0
            fr = ""
            if chg == "added" or prev is None:
                added_cnt += 1
                chg = "added"
            else:
                mod_cnt += 1
        else:
            st = prev["status"]
            pc, fc, sc, tc, ms = prev["pass_count"], prev["fail_count"], prev["skip_count"], prev["todo_count"], prev["elapsed_ms"]
            fr = prev["frozen_reason"]
            inh_cnt += 1
        rows.append((ver, p, path_to_dir(p), st, pc, fc, sc, tc, ms, chg, fr, ts))

    con.executemany(
        """
        INSERT INTO test_files
          (version, path, dir, status, pass_count, fail_count, skip_count, todo_count, elapsed_ms, upstream_change, frozen_reason, updated_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
        ON CONFLICT(version, path) DO NOTHING
        """,
        rows,
    )
    con.commit()
    print(f"Seeded version {ver}: total={len(rows)} (added={added_cnt}, modified={mod_cnt}, inherited={inh_cnt}, deleted={len(deleted)})")


def cmd_record(con: sqlite3.Connection, args: argparse.Namespace) -> None:
    ts = now_iso()
    p = norm_path(args.path)
    con.execute(
        """
        INSERT INTO test_files
          (version, path, dir, status, pass_count, fail_count, skip_count, todo_count, elapsed_ms, upstream_change, frozen_reason, updated_at)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 'unchanged', ?, ?)
        ON CONFLICT(version, path) DO UPDATE SET
          status=excluded.status,
          pass_count=excluded.pass_count,
          fail_count=excluded.fail_count,
          skip_count=excluded.skip_count,
          todo_count=excluded.todo_count,
          elapsed_ms=excluded.elapsed_ms,
          frozen_reason=excluded.frozen_reason,
          updated_at=excluded.updated_at
        """,
        (args.version, p, path_to_dir(p), args.status, args.pass_count, args.fail_count, args.skip_count, args.todo_count, args.elapsed_ms, args.frozen_reason or "", ts),
    )
    if args.cases_json:
        cases = json.loads(args.cases_json)
        con.executemany(
            """
            INSERT INTO test_cases (version, path, name, status, error_summary, updated_at)
            VALUES (?, ?, ?, ?, ?, ?)
            ON CONFLICT(version, path, name) DO UPDATE SET
              status=excluded.status,
              error_summary=excluded.error_summary,
              updated_at=excluded.updated_at
            """,
            [(args.version, p, c["name"], c["status"], c.get("error", "")[:200], ts) for c in cases],
        )
    con.commit()
    print(f"Recorded [{args.version}] {p}: {args.status} ({args.pass_count} pass, {args.fail_count} fail)")


def parse_bun_test_output(output: str) -> tuple[int, int, int, int, list[dict[str, str]]]:
    pass_c = fail_c = skip_c = todo_c = 0
    cases: list[dict[str, str]] = []
    for line in output.splitlines():
        s = line.strip()
        if s.startswith("✓ ") or s.startswith("(pass) "):
            name = re.sub(r"\s+\[\d+(?:\.\d+)?m?s\]$", "", s[2:] if s.startswith("✓ ") else s[7:])
            cases.append({"name": name, "status": "PASS"})
        elif s.startswith("✗ ") or s.startswith("(fail) "):
            name = re.sub(r"\s+\[\d+(?:\.\d+)?m?s\]$", "", s[2:] if s.startswith("✗ ") else s[7:])
            cases.append({"name": name, "status": "FAIL"})
        elif s.startswith("» ") or s.startswith("(skip) "):
            name = s[2:] if s.startswith("» ") else s[7:]
            cases.append({"name": name, "status": "SKIP"})
        elif s.startswith("✎ ") or s.startswith("(todo) "):
            name = s[2:] if s.startswith("✎ ") else s[7:]
            cases.append({"name": name, "status": "TODO"})
        m = re.match(r"^(\d+)\s+pass$", s)
        if m:
            pass_c = int(m.group(1))
        m = re.match(r"^(\d+)\s+fail$", s)
        if m:
            fail_c = int(m.group(1))
        m = re.match(r"^(\d+)\s+skip$", s)
        if m:
            skip_c = int(m.group(1))
        m = re.match(r"^(\d+)\s+todo$", s)
        if m:
            todo_c = int(m.group(1))
    return pass_c, fail_c, skip_c, todo_c, cases


def cmd_run(con: sqlite3.Connection, args: argparse.Namespace) -> None:
    ts = now_iso()
    for raw_p in args.paths:
        p = norm_path(raw_p)
        t0 = dt.datetime.now(dt.timezone.utc)
        cmd = [args.bun, "test", p, f"--timeout={args.timeout}"]
        if args.max_concurrency:
            cmd.append(f"--max-concurrency={args.max_concurrency}")
        try:
            res = subprocess.run(cmd, cwd=str(ROOT), text=True, capture_output=True, timeout=args.file_timeout)
            combined = res.stdout + "\n" + res.stderr
            elapsed = int((dt.datetime.now(dt.timezone.utc) - t0).total_seconds() * 1000)
            pc, fc, sc, tc, cases = parse_bun_test_output(combined)
            status = "PASS" if res.returncode == 0 and fc == 0 else "FAIL"
        except subprocess.TimeoutExpired:
            elapsed = args.file_timeout * 1000
            pc = fc = sc = tc = 0
            cases = []
            status = "TIMEOUT"

        con.execute(
            """
            INSERT INTO test_files
              (version, path, dir, status, pass_count, fail_count, skip_count, todo_count, elapsed_ms, upstream_change, frozen_reason, updated_at)
            VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 'unchanged', '', ?)
            ON CONFLICT(version, path) DO UPDATE SET
              status=excluded.status,
              pass_count=excluded.pass_count,
              fail_count=excluded.fail_count,
              skip_count=excluded.skip_count,
              todo_count=excluded.todo_count,
              elapsed_ms=excluded.elapsed_ms,
              updated_at=excluded.updated_at
            """,
            (args.version, p, path_to_dir(p), status, pc, fc, sc, tc, elapsed, ts),
        )
        if cases:
            con.executemany(
                """
                INSERT INTO test_cases (version, path, name, status, error_summary, updated_at)
                VALUES (?, ?, ?, ?, '', ?)
                ON CONFLICT(version, path, name) DO UPDATE SET
                  status=excluded.status,
                  updated_at=excluded.updated_at
                """,
                [(args.version, p, c["name"], c["status"], ts) for c in cases],
            )
        con.commit()
        print(f"[{args.version}] {status:7s} {p} ({pc} pass, {fc} fail, {sc} skip, {elapsed}ms)")


def latest_version(con: sqlite3.Connection) -> str:
    row = con.execute("SELECT version FROM versions ORDER BY created_at DESC LIMIT 1").fetchone()
    if not row:
        print("No versions in stats.db yet.", file=sys.stderr)
        sys.exit(1)
    return row["version"]


def cmd_summary(con: sqlite3.Connection, args: argparse.Namespace) -> None:
    ver = args.version or latest_version(con)
    vrow = con.execute("SELECT * FROM versions WHERE version = ?", (ver,)).fetchone()
    print(f"=== CapBun Test Stats: v{ver} (ref={vrow['upstream_ref']}, cp={vrow['cp_commit']}) ===")
    total = 0
    for r in con.execute(
        "SELECT status, COUNT(*) AS cnt, SUM(pass_count) AS pc, SUM(fail_count) AS fc FROM test_files WHERE version=? GROUP BY status ORDER BY cnt DESC",
        (ver,),
    ):
        total += r["cnt"]
        print(f"  {r['status']:14s}: {r['cnt']:5d} files  (recorded cases: {r['pc'] or 0} pass, {r['fc'] or 0} fail)")
    print(f"  {'TOTAL':14s}: {total:5d} files")
    print("\nBy upstream_change:")
    for r in con.execute(
        "SELECT upstream_change, status, COUNT(*) AS cnt FROM test_files WHERE version=? GROUP BY upstream_change, status ORDER BY upstream_change, cnt DESC",
        (ver,),
    ):
        print(f"  {r['upstream_change']:10s} / {r['status']:14s}: {r['cnt']:5d}")


def cmd_diff(con: sqlite3.Connection, args: argparse.Namespace) -> None:
    v1, v2 = args.v1, args.v2
    print(f"=== Diff v{v1} -> v{v2} ===")
    regs = con.execute(
        """
        SELECT a.path, a.status AS s1, b.status AS s2
        FROM test_files a JOIN test_files b ON a.path = b.path
        WHERE a.version = ? AND b.version = ? AND a.status = 'PASS' AND b.status IN ('FAIL', 'TIMEOUT')
        ORDER BY a.path
        """,
        (v1, v2),
    ).fetchall()
    print(f"Regressions (PASS -> FAIL/TIMEOUT): {len(regs)}")
    for r in regs[:30]:
        print(f"  - {r['path']} ({r['s1']} -> {r['s2']})")

    pend = con.execute(
        "SELECT upstream_change, COUNT(*) AS cnt FROM test_files WHERE version=? AND status='PENDING' GROUP BY upstream_change",
        (v2,),
    ).fetchall()
    print("Remaining PENDING in v2:", {r["upstream_change"]: r["cnt"] for r in pend})


def cmd_report(con: sqlite3.Connection, args: argparse.Namespace) -> None:
    ver = args.version or latest_version(con)
    vrows = con.execute("SELECT * FROM versions ORDER BY created_at DESC").fetchall()
    lines = [
        "# CP-Bun 多版本测试进度账本（由 `test/stats.db` 自动生成）",
        "",
        f"> **单一事实源**：`test/stats.db`（WAL SQLite） | **当前活跃版本**：`v{ver}` | **生成时间**：{now_iso()}",
        "> 请勿手工编辑本文件；使用 `python3 scripts/stats_db.py run|record|report` 更新。",
        "",
        "## 一、版本总览",
        "",
        "| 版本 | 上游 Ref | CP Commit | 总文件 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |",
        "| :--- | :--- | :--- | :---: | :---: | :---: | :---: | :---: |",
    ]
    for vr in vrows:
        v = vr["version"]
        counts = {r["status"]: r["c"] for r in con.execute("SELECT status, COUNT(*) AS c FROM test_files WHERE version=? GROUP BY status", (v,))}
        tot = sum(counts.values())
        p_c = counts.get("PASS", 0)
        f_c = counts.get("FAIL", 0) + counts.get("TIMEOUT", 0)
        fr_c = counts.get("FROZEN_WEBKIT", 0) + counts.get("FROZEN_ENV", 0)
        pe_c = counts.get("PENDING", 0)
        lines.append(f"| `{v}` | `{vr['upstream_ref']}` | `{vr['cp_commit']}` | {tot} | {p_c} | {f_c} | {fr_c} | {pe_c} |")

    lines += ["", f"## 二、v{ver} 目录分布（按失败/待测排序）", "", "| 目录 | 总数 | PASS | FAIL/TIMEOUT | FROZEN | PENDING |", "| :--- | :---: | :---: | :---: | :---: | :---: |"]
    for r in con.execute(
        """
        SELECT dir,
               COUNT(*) AS tot,
               SUM(CASE WHEN status='PASS' THEN 1 ELSE 0 END) AS p,
               SUM(CASE WHEN status IN ('FAIL','TIMEOUT') THEN 1 ELSE 0 END) AS f,
               SUM(CASE WHEN status IN ('FROZEN_WEBKIT','FROZEN_ENV') THEN 1 ELSE 0 END) AS fr,
               SUM(CASE WHEN status='PENDING' THEN 1 ELSE 0 END) AS pe
        FROM test_files WHERE version=?
        GROUP BY dir
        ORDER BY f DESC, pe DESC, dir ASC
        """,
        (ver,),
    ):
        lines.append(f"| `{r['dir']}` | {r['tot']} | {r['p']} | {r['f']} | {r['fr']} | {r['pe']} |")

    fails = con.execute(
        "SELECT path, status, pass_count, fail_count, frozen_reason FROM test_files WHERE version=? AND status IN ('FAIL','TIMEOUT') ORDER BY status, path",
        (ver,),
    ).fetchall()
    if fails:
        lines += ["", f"## 三、v{ver} 失败 / 超时明细", "", "| 状态 | 文件 | Pass/Fail | 说明 |", "| :--- | :--- | :---: | :--- |"]
        for r in fails:
            lines.append(f"| `{r['status']}` | `{r['path']}` | {r['pass_count']}/{r['fail_count']} | {r['frozen_reason']} |")

    frozen_groups = con.execute(
        "SELECT status, dir, frozen_reason, COUNT(*) AS cnt FROM test_files WHERE version=? AND status IN ('FROZEN_WEBKIT','FROZEN_ENV') GROUP BY status, dir, frozen_reason ORDER BY cnt DESC, dir ASC",
        (ver,),
    ).fetchall()
    if frozen_groups:
        lines += ["", f"## 四、v{ver} 显式冻结分组汇总", "", "| 状态 | 目录 | 文件数 | 原因 |", "| :--- | :--- | :---: | :--- |"]
        for r in frozen_groups:
            lines.append(f"| `{r['status']}` | `{r['dir']}` | {r['cnt']} | {r['frozen_reason']} |")

    STATS_MD.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Generated {STATS_MD} ({len(lines)} lines) for v{ver}")


def main() -> None:
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="cmd", required=True)

    sub.add_parser("init").set_defaults(func=cmd_init)
    sub.add_parser("seed-145").set_defaults(func=cmd_seed_145)

    p_sv = sub.add_parser("seed-version")
    p_sv.add_argument("version")
    p_sv.add_argument("--from-version", default="")
    p_sv.add_argument("--from-ref", required=True)
    p_sv.add_argument("--to-ref", required=True)
    p_sv.add_argument("--ref-repo", default="../bun-ref")
    p_sv.add_argument("--from-ref-tree", action="store_true")
    p_sv.add_argument("--webkit-rev", default="")
    p_sv.add_argument("--note", default="")
    p_sv.set_defaults(func=cmd_seed_version)

    p_rec = sub.add_parser("record")
    p_rec.add_argument("path")
    p_rec.add_argument("--version", required=True)
    p_rec.add_argument("--status", required=True)
    p_rec.add_argument("--pass-count", type=int, default=0)
    p_rec.add_argument("--fail-count", type=int, default=0)
    p_rec.add_argument("--skip-count", type=int, default=0)
    p_rec.add_argument("--todo-count", type=int, default=0)
    p_rec.add_argument("--elapsed-ms", type=int, default=0)
    p_rec.add_argument("--frozen-reason", default="")
    p_rec.add_argument("--cases-json", default="")
    p_rec.set_defaults(func=cmd_record)

    p_run = sub.add_parser("run")
    p_run.add_argument("paths", nargs="+")
    p_run.add_argument("--version", required=True)
    p_run.add_argument("--bun", default="./build/release/bun")
    p_run.add_argument("--timeout", type=int, default=15000)
    p_run.add_argument("--file-timeout", type=int, default=60)
    p_run.add_argument("--max-concurrency", type=int, default=0)
    p_run.set_defaults(func=cmd_run)

    p_sum = sub.add_parser("summary")
    p_sum.add_argument("--version", default="")
    p_sum.set_defaults(func=cmd_summary)

    p_dif = sub.add_parser("diff")
    p_dif.add_argument("v1")
    p_dif.add_argument("v2")
    p_dif.set_defaults(func=cmd_diff)

    p_rep = sub.add_parser("report")
    p_rep.add_argument("--version", default="")
    p_rep.set_defaults(func=cmd_report)

    args = p.parse_args()
    con = connect()
    try:
        args.func(con, args)
    finally:
        con.close()


if __name__ == "__main__":
    main()
