#!/usr/bin/env python3
"""RAVENGROUNDS balance dashboard — a local development tool.

Serves a small admin UI that edits the balance CSVs, rebuilds the cartridge and
runs headless seed simulations. Everything it mutates lives in `assets/data`,
which is packed into the `.sqfs` at build time: balance is an *input* to the
deterministic function, never something injected while the game runs. That is
what keeps this tool from threatening on-chain verification (see AGENTS.md,
section 5).

It binds to the loopback interface only, and it refuses to write anywhere but
the three known balance files.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
DATA = ROOT / "assets" / "data"
BACKUP = HERE / ".backup"
DUMP_SRC = HERE / "db_dump.c"
DUMP_BIN = HERE / "db_dump"
CART = ROOT / "ravengrounds.sqfs"

HOST = "127.0.0.1"
PORT = int(os.environ.get("RG_DASH_PORT", "8787"))

# Mirrors RG_CSV_MAX_ROWS / RG_CSV_MAX_COLS in src/core/rg_csv.h.
MAX_ROWS = 64
MAX_COLS = 32

# rg_csv.c splits on bare commas and trims whitespace; it has no quoting, so a
# cell containing any of these would silently shift every column after it.
FORBIDDEN_IN_CELL = {",", "\n", "\r", '"', "#"}

# Endpoints that mutate state; POST-only, so the UI must never GET them.
ACTION_ROUTES = ("/api/save", "/api/build", "/api/simulate", "/api/play", "/api/revert")


def riv_env() -> dict[str, str]:
    """Environment for SDK commands, defaulting to the usual install path."""
    env = dict(os.environ)
    env.setdefault(
        "RIVEMU_SDK", str(Path.home() / ".local/share/riv/rivos-sdk.ext2")
    )
    return env


def run(cmd: list[str], timeout: int = 600, full: bool = False) -> dict:
    """Runs a command. `full` keeps the whole stdout: the default trims it to
    the tail, which is fine for build logs but would corrupt parsed data."""
    start = time.time()
    try:
        proc = subprocess.run(
            cmd,
            cwd=ROOT,
            env=riv_env(),
            capture_output=True,
            text=True,
            timeout=timeout,
        )
        return {
            "ok": proc.returncode == 0,
            "code": proc.returncode,
            "stdout": proc.stdout if full else proc.stdout[-8000:],
            "stderr": proc.stderr[-8000:],
            "seconds": round(time.time() - start, 2),
        }
    except subprocess.TimeoutExpired:
        return {
            "ok": False,
            "code": -1,
            "stdout": "",
            "stderr": f"timed out after {timeout}s",
            "seconds": round(time.time() - start, 2),
        }
    except FileNotFoundError as exc:
        return {"ok": False, "code": -1, "stdout": "", "stderr": str(exc), "seconds": 0.0}


def ensure_dump() -> dict:
    """Compiles the ground-truth dump tool against the real src/core parser."""
    if DUMP_BIN.exists() and DUMP_BIN.stat().st_mtime > DUMP_SRC.stat().st_mtime:
        return {"ok": True}
    core = sorted((ROOT / "src" / "core").glob("*.c"))
    cmd = [
        "gcc",
        "-std=c99",
        "-O1",
        "-I",
        str(ROOT / "src"),
        str(DUMP_SRC),
        *[str(p) for p in core],
        "-o",
        str(DUMP_BIN),
    ]
    return run(cmd, timeout=120)


def parse_db(config: Path, classes: Path, skills: Path) -> dict:
    """Runs the cartridge's own parser and returns its JSON verdict."""
    built = ensure_dump()
    if not built["ok"]:
        return {"ok": False, "errors": [built["stderr"] or "failed to build db_dump"]}
    result = run([str(DUMP_BIN), str(config), str(classes), str(skills)], timeout=60, full=True)
    if not result["ok"]:
        return {"ok": False, "errors": [result["stderr"] or "db_dump failed"]}
    try:
        return json.loads(result["stdout"])
    except json.JSONDecodeError as exc:
        return {"ok": False, "errors": [f"db_dump emitted invalid JSON: {exc}"]}


def read_csv_parts(path: Path) -> tuple[str, list[str], list[list[str]]]:
    """Splits a balance file into its `#` header comment, columns and rows."""
    text = path.read_text(encoding="utf-8")
    header = ""
    columns: list[str] = []
    rows: list[list[str]] = []
    for line in text.splitlines():
        stripped = line.strip()
        if not stripped:
            continue
        if stripped.startswith("#"):
            if not header:
                header = stripped
                columns = [c.strip() for c in stripped.lstrip("#").split(",")]
            continue
        rows.append([cell.strip() for cell in stripped.split(",")])
    return header, columns, rows


def validate_rows(columns: list[str], rows: list[list[str]]) -> list[str]:
    """Structural checks. The final word is always the C parser itself."""
    errors: list[str] = []
    if not columns:
        errors.append("missing the '#'-prefixed header line")
    if len(columns) > MAX_COLS:
        errors.append(f"header declares {len(columns)} columns, the parser caps at {MAX_COLS}")
    if len(rows) > MAX_ROWS:
        errors.append(f"{len(rows)} rows, the parser caps at {MAX_ROWS}")
    for index, row in enumerate(rows, start=1):
        if len(row) != len(columns):
            errors.append(
                f"row {index} has {len(row)} cells but the header declares {len(columns)}"
            )
        for cell in row:
            bad = FORBIDDEN_IN_CELL & set(cell)
            if bad:
                errors.append(
                    f"row {index}: cell contains {''.join(sorted(bad))!r}, "
                    "which the CSV parser cannot represent"
                )
    return errors


def match_style(old: str, new: str) -> str:
    """Keeps each file's numeric convention.

    The balance CSVs write whole numbers as `100.0`. A cell that was float
    styled stays float styled when the replacement is a whole number, so a
    slider drag does not rewrite `100.0` as `100` and pollute the diff. The C
    parser reads both identically; this is only about keeping the data tidy.
    """
    if not re.fullmatch(r"\d+", new or ""):
        return new
    if re.fullmatch(r"\d+\.0+", old or ""):
        return new + ".0"
    return new


def write_rows(
    path: Path,
    header: str,
    columns: list[str],
    rows: list[list[str]],
    old_rows: list[list[str]] | None = None,
) -> None:
    lines = [header if header else "# " + ",".join(columns)]
    for index, row in enumerate(rows):
        if old_rows is not None and index < len(old_rows):
            old = old_rows[index]
            row = [
                match_style(old[c] if c < len(old) else "", cell)
                for c, cell in enumerate(row)
            ]
        lines.append(",".join(row))
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def snapshot() -> None:
    """Keeps a pre-dashboard copy so 'revert' never has to touch git."""
    BACKUP.mkdir(parents=True, exist_ok=True)
    for name in ("game_config.csv", "classes.csv", "skills.csv"):
        target = BACKUP / name
        if not target.exists() and (DATA / name).exists():
            shutil.copy2(DATA / name, target)


def commit_via_parser(path: Path, header: str, columns: list[str], rows: list[str]) -> dict:
    """Writes to a temp file, lets the C parser bless it, then swaps it in.

    Using the cartridge's own parser as the gate is the whole point: the
    dashboard can never persist a file the game would read differently.
    """
    errors = validate_rows(columns, rows)
    if errors:
        return {"ok": False, "errors": errors}

    fd, tmp_name = tempfile.mkstemp(suffix=".csv", dir=str(path.parent))
    os.close(fd)
    tmp = Path(tmp_name)
    try:
        _, _, old_rows = read_csv_parts(path)
        write_rows(tmp, header, columns, rows, old_rows)
        verdict = parse_db(
            tmp,
            DATA / "classes.csv" if path.name != "classes.csv" else tmp,
            DATA / "skills.csv" if path.name != "skills.csv" else tmp,
        )
        # Only the edited file is under test; the other two keep their own
        # current content, so a bad skills.csv cannot block config edits.
        if path.name != "game_config.csv":
            verdict = parse_db(DATA / "game_config.csv", tmp, DATA / "skills.csv") \
                if path.name == "classes.csv" else \
                parse_db(DATA / "game_config.csv", DATA / "classes.csv", tmp)
        if not verdict.get("ok"):
            return {"ok": False, "errors": verdict.get("errors", ["parser rejected the file"])}
        snapshot()
        os.replace(tmp, path)
    finally:
        if tmp.exists():
            tmp.unlink()
    return {"ok": True, "errors": []}


def cartridge_state() -> dict:
    sqfs = CART.stat() if CART.exists() else None
    newest = 0.0
    for pattern in ("src/**/*.c", "src/**/*.h", "assets/data/*"):
        for path in ROOT.glob(pattern):
            if path.is_file():
                newest = max(newest, path.stat().st_mtime)
    return {
        "exists": sqfs is not None,
        "bytes": sqfs.st_size if sqfs else 0,
        "built_at": time.strftime("%H:%M:%S", time.localtime(sqfs.st_mtime)) if sqfs else None,
        "stale": bool(sqfs) and sqfs.st_mtime < newest,
    }


def do_build() -> dict:
    result = run(["make", "build"], timeout=900)
    result["cartridge"] = cartridge_state()
    return result


def do_simulate(seed: int, frames: int) -> dict:
    """Rebuilds if the balance data moved on, then runs headless.

    Rebuilding here matters: the CSVs are packed into the `.sqfs`, so an edit
    only reaches the game through a fresh build. Skipping it would silently
    simulate the previous balance and hand back a stale verdict.
    """
    if not CART.exists() or cartridge_state()["stale"]:
        built = do_build()
        if not built["ok"]:
            return {"ok": False, "errors": [built["stderr"]], "build": built}

    incard = Path(tempfile.mkstemp(suffix=".incard", dir="/tmp")[1])
    outcard = Path(tempfile.mkstemp(suffix=".outcard", dir="/tmp")[1])
    try:
        incard.write_text(f"seed={seed}", encoding="utf-8")
        result = run(
            [
                "rivemu",
                "-quiet",
                "-no-window",
                f"-cartridge={CART}",
                f"-load-incard={incard}",
                f"-stop-frame={frames}",
                "-print-final-hash",
                "-print-outhash",
                f"-save-outcard={outcard}",
            ],
            timeout=600,
        )
        card = outcard.read_text(encoding="utf-8", errors="replace") if outcard.exists() else ""
        return {
            "ok": result["ok"],
            "errors": [] if result["ok"] else [result["stderr"]],
            "stdout": result["stdout"],
            "stderr": result["stderr"],
            "seconds": result["seconds"],
            "outcard": card,
            "outcard_bytes": len(card),
        }
    finally:
        for path in (incard, outcard):
            if path.exists():
                path.unlink()


def do_play() -> dict:
    if not CART.exists():
        return {"ok": False, "errors": ["no cartridge built yet — press Build first"]}
    subprocess.Popen(
        ["rivemu", f"-cartridge={CART}"],
        cwd=ROOT,
        env=riv_env(),
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        start_new_session=True,
    )
    return {"ok": True, "errors": []}


class Handler(BaseHTTPRequestHandler):
    server_version = "RGDashboard/1.0"

    def log_message(self, fmt: str, *args) -> None:
        sys.stderr.write("[dash] " + fmt % args + "\n")

    def _send(self, payload: dict, status: int = 200) -> None:
        body = json.dumps(payload).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _send_html(self, text: str) -> None:
        body = text.encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _read_body(self) -> dict:
        length = int(self.headers.get("Content-Length", "0"))
        if length <= 0 or length > 4_000_000:
            return {}
        try:
            return json.loads(self.rfile.read(length).decode("utf-8"))
        except (json.JSONDecodeError, UnicodeDecodeError):
            return {}

    def do_GET(self) -> None:
        if self.path in ("/", "/index.html"):
            self._send_html((HERE / "index.html").read_text(encoding="utf-8"))
            return
        if self.path == "/api/state":
            self._send(self.state())
            return
        if self.path.rstrip("/") in ACTION_ROUTES:
            self._send(
                {
                    "ok": False,
                    "errors": [f"{self.path} is an action and must be POSTed"],
                },
                status=405,
            )
            return
        self._send({"ok": False, "errors": ["not found"]}, status=404)

    def do_POST(self) -> None:
        body = self._read_body()
        route = self.path.rstrip("/")

        if route == "/api/save":
            self._send(self.save(body))
            return
        if route == "/api/build":
            self._send(do_build())
            return
        if route == "/api/simulate":
            seed = int(body.get("seed", 1) or 1)
            frames = max(1, min(6000, int(body.get("frames", 600) or 600)))
            self._send(do_simulate(seed, frames))
            return
        if route == "/api/play":
            self._send(do_play())
            return
        if route == "/api/revert":
            self._send(self.revert())
            return
        self._send({"ok": False, "errors": ["not found"]}, status=404)

    def state(self) -> dict:
        files = {}
        for name in ("game_config.csv", "classes.csv", "skills.csv"):
            path = DATA / name
            header, columns, rows = read_csv_parts(path)
            files[name] = {
                "header": header,
                "columns": columns,
                "rows": rows,
                "dirty": self.is_dirty(name),
            }
        return {
            "ok": True,
            "files": files,
            "parsed": parse_db(DATA / "game_config.csv", DATA / "classes.csv", DATA / "skills.csv"),
            "cartridge": cartridge_state(),
            "sdk": {
                "rivemu": bool(shutil.which("rivemu")),
                "sdk_image": Path(riv_env()["RIVEMU_SDK"]).exists(),
            },
            "backup": BACKUP.exists(),
        }

    @staticmethod
    def is_dirty(name: str) -> bool:
        backup = BACKUP / name
        current = DATA / name
        if not backup.exists() or not current.exists():
            return False
        return backup.read_bytes() != current.read_bytes()

    def save(self, body: dict) -> dict:
        name = str(body.get("file", ""))
        if name not in ("game_config.csv", "classes.csv", "skills.csv"):
            return {"ok": False, "errors": ["unknown file"]}
        columns = [str(c) for c in body.get("columns", [])]
        rows = [[str(cell) for cell in row] for row in body.get("rows", [])]
        header = str(body.get("header", ""))

        outcome = commit_via_parser(DATA / name, header, columns, rows)
        outcome["file"] = name
        if outcome["ok"]:
            outcome["parsed"] = parse_db(
                DATA / "game_config.csv", DATA / "classes.csv", DATA / "skills.csv"
            )
            outcome["cartridge"] = cartridge_state()
        return outcome

    def revert(self) -> dict:
        if not BACKUP.exists():
            return {"ok": False, "errors": ["no snapshot taken yet"]}
        for name in ("game_config.csv", "classes.csv", "skills.csv"):
            source = BACKUP / name
            if not source.exists():
                continue
            # Content only, then touch it: copy2 would carry the snapshot's old
            # timestamp, which makes the restored file look older than the
            # cartridge and silently skips the rebuild the revert depends on.
            shutil.copyfile(source, DATA / name)
            os.utime(DATA / name, None)
        return self.state()


def main() -> None:
    if not DATA.is_dir():
        sys.exit(f"cannot find assets/data at {DATA}")
    snapshot()
    server = ThreadingHTTPServer((HOST, PORT), Handler)
    print(f"RAVENGROUNDS dashboard  ->  http://{HOST}:{PORT}")
    print(f"  repo    {ROOT}")
    print(f"  data    {DATA}")
    print("  edits are written to the balance CSVs and packed into the .sqfs on build;")
    print("  nothing is injected while the game runs, so determinism is untouched.")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nbye")


if __name__ == "__main__":
    main()
