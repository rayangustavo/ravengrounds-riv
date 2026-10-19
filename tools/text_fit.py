#!/usr/bin/env python3
"""Audit every drawn UI string against the 240px budget.

The F4 fonts are wider than libriv's built-ins (5px and 7px per character
instead of 4px and 6px), so a label that used to fit can silently run off the
screen edge. This tool reads the renderer, reconstructs each `riv_draw_text`
call's pen position and width, and reports the ones that do not fit.

It understands the file's own conventions:

* the call is `riv_draw_text(text, RG_UI_FONT_*, anchor, x, y, size, colour)`;
* `RG_UI_FONT_BODY` advances 5px per character, `RG_UI_FONT_HEAD` 7px
  (`riv_draw_text_ex` is called with `spacing = 0`, so the cell width *is* the
  advance — see `rg_ui_text_shadowed`);
* `RIV_TOPLEFT` starts at `x`, `RIV_TOPRIGHT` ends at `x`,
  `RIV_CENTER` is centred on `x`; the `RIV_BOTTOM*` anchors add nothing
  horizontally;
* `riv_tprintf`/`riv_snprintf` format strings have their conversions widened to
  a pessimistic digit count, so `%d` is measured as 4 characters.

Call sites whose string is a bare variable (the local a `snprintf` wrote into,
or a name straight from the database) cannot be measured statically; they are
counted and listed as skipped rather than silently passing.

Usage:
  tools/text_fit.py                 # audit src/ui/rg_ui_draw.c
  tools/text_fit.py --all           # audit every src/ui/*.c renderer
  tools/text_fit.py -v              # also list the strings that fit
  tools/text_fit.py --list-skipped  # and the ones it could not measure
"""

from __future__ import annotations

import argparse
import ast
import operator
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# Advance of one character, by the font role the call site names (ADR-0003).
ADVANCE = {
    "RG_UI_FONT_BODY": 5,
    "RG_UI_FONT_HEAD": 7,
}

SCREEN_W = 240

# Pessimistic widths for printf conversions: how many characters the widest
# plausible value needs.
CONVERSION_WIDTH = {
    "d": 4,
    "i": 4,
    "u": 4,
    "x": 4,
    "f": 6,
    "s": 8,
    "c": 1,
}

RIGHT_ANCHORS = {"RIV_TOPRIGHT", "RIV_BOTTOMRIGHT"}
CENTER_ANCHORS = {"RIV_TOPCENTER", "RIV_BOTTOMCENTER", "RIV_CENTER"}
LEFT_ANCHORS = {"RIV_TOPLEFT", "RIV_BOTTOMLEFT"}


def split_args(call: str) -> list[str]:
    """Split a C argument list on its top-level commas."""
    args: list[str] = []
    depth = 0
    current: list[str] = []
    in_string = False
    escaped = False
    for ch in call:
        if in_string:
            current.append(ch)
            if escaped:
                escaped = False
            elif ch == "\\":
                escaped = True
            elif ch == '"':
                in_string = False
            continue
        if ch == '"':
            in_string = True
            current.append(ch)
            continue
        if ch in "([":
            depth += 1
        elif ch in ")]":
            depth -= 1
        if ch == "," and depth == 0:
            args.append("".join(current).strip())
            current = []
            continue
        current.append(ch)
    tail = "".join(current).strip()
    if tail:
        args.append(tail)
    return args


def call_sites(source: str):
    """Yield (line number, argument list) for every `riv_draw_text` call."""
    for match in re.finditer(r"\briv_draw_text\(", source):
        start = match.end()
        line = source.count("\n", 0, match.start()) + 1
        depth = 1
        i = start
        in_string = False
        escaped = False
        while i < len(source) and depth > 0:
            ch = source[i]
            if in_string:
                if escaped:
                    escaped = False
                elif ch == "\\":
                    escaped = True
                elif ch == '"':
                    in_string = False
            elif ch == '"':
                in_string = True
            elif ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
            i += 1
        yield line, split_args(source[start : i - 1])


# Layout constants the call sites use in their x/y expressions. Values mirror
# rg_ui.h / rg_ui_draw.c; an unknown identifier makes the expression
# unmeasurable (it depends on a local, so the tool cannot know it).
SYMBOLS = {
    "RG_UI_SCREEN_WIDTH": 240,
    "RG_UI_SCREEN_HEIGHT": 136,
    "RG_UI_SHOP_HEADER_Y": 3,
    "RG_UI_SHOP_ROW_H": 14,
    "RG_UI_SHOP_HINT_Y": 119,
    "RG_UI_SHOP_KEY_Y": 127,
}

_SAFE_OPS = {
    ast.Add: operator.add,
    ast.Sub: operator.sub,
    ast.Mult: operator.mul,
    ast.Div: operator.floordiv,  # C integer division
    ast.FloorDiv: operator.floordiv,
    ast.Mod: operator.mod,
    ast.USub: operator.neg,
    ast.UAdd: operator.pos,
}


def _eval_node(node: ast.AST) -> int:
    if isinstance(node, ast.Expression):
        return _eval_node(node.body)
    if isinstance(node, ast.Constant):
        if isinstance(node.value, int) and not isinstance(node.value, bool):
            return node.value
        raise ValueError("not an int constant")
    if isinstance(node, ast.BinOp) and type(node.op) in _SAFE_OPS:
        return _SAFE_OPS[type(node.op)](_eval_node(node.left), _eval_node(node.right))
    if isinstance(node, ast.UnaryOp) and type(node.op) in _SAFE_OPS:
        return _SAFE_OPS[type(node.op)](_eval_node(node.operand))
    raise ValueError("unsupported expression")


def parse_int(expr: str) -> int | None:
    """Evaluate a C integer constant expression, or None if it depends on a
    local. Only literals and the known layout constants are accepted."""
    expr = expr.strip()
    try:
        return int(expr)
    except ValueError:
        pass
    resolved = re.sub(
        r"\b[A-Za-z_]\w*\b",
        lambda m: str(SYMBOLS[m.group(0)]) if m.group(0) in SYMBOLS else m.group(0),
        expr,
    )
    try:
        return _eval_node(ast.parse(resolved, mode="eval"))
    except (SyntaxError, ValueError):
        return None


def format_width(fmt: str, string_width: int = 10) -> int | None:
    """Characters a printf format string renders, or None if undecidable."""
    out = 0
    i = 0
    while i < len(fmt):
        if fmt[i] != "%":
            out += 1
            i += 1
            continue
        i += 1
        if i < len(fmt) and fmt[i] == "%":
            out += 1
            i += 1
            continue
        while i < len(fmt) and fmt[i] in "-+ #0":
            i += 1
        digits = ""
        while i < len(fmt) and fmt[i].isdigit():
            digits += fmt[i]
            i += 1
        if i < len(fmt) and fmt[i] == ".":
            i += 1
            while i < len(fmt) and fmt[i].isdigit():
                i += 1
        while i < len(fmt) and fmt[i] in "lhLz":
            i += 1
        if i >= len(fmt):
            return None
        conv = fmt[i]
        i += 1
        if conv == "s":
            out += string_width
            continue
        out += int(digits) if digits else CONVERSION_WIDTH.get(conv, 4)
    return out


def unwrap_literal(arg: str) -> str | None:
    m = re.match(r'^"((?:[^"\\]|\\.)*)"\s*$', arg.strip())
    if not m:
        return None
    return m.group(1).replace('\\"', '"').replace("\\\\", "\\")


def text_width(arg: str, string_width: int = 10) -> int | None:
    """Characters rendered by a first argument, or None when unmeasurable."""
    arg = arg.strip()
    literal = unwrap_literal(arg)
    if literal is not None:
        return len(literal)
    m = re.match(r'^riv_tprintf\(\s*"((?:[^"\\]|\\.)*)"', arg)
    if m:
        return format_width(m.group(1).replace('\\"', '"').replace("\\\\", "\\"), string_width)
    return None


def describe_span(anchor: str, x: int, width: int) -> tuple[int, int]:
    if anchor in RIGHT_ANCHORS:
        return x - width, x
    if anchor in CENTER_ANCHORS:
        half = width // 2
        return x - half, x - half + width
    return x, x + width


def audit(path: Path, args) -> list[str]:
    """Measure every measurable call in one source file; return its overruns."""
    source = path.read_text(encoding="utf-8")

    fits = 0
    skipped: list[int] = []
    overruns: list[str] = []

    for lineno, call in call_sites(source):
        if len(call) < 4:
            skipped.append(lineno)
            continue
        role = call[1].strip()
        anchor = call[2].strip()
        advance = ADVANCE.get(role)
        if advance is None:
            skipped.append(lineno)
            continue
        width_chars = text_width(call[0], args.string_width)
        if width_chars is None:
            skipped.append(lineno)
            continue
        x = parse_int(call[3])
        if x is None:
            skipped.append(lineno)
            continue

        width = width_chars * advance
        span = describe_span(anchor, x, width)
        label = " ".join(call[0].split())
        if len(label) > 58:
            label = label[:55] + "..."
        if span[0] < 0 or span[1] > SCREEN_W:
            overruns.append(
                f"{path.name}:{lineno}: spans {span[0]}..{span[1]} "
                f"({anchor}, x={x}, {width}px)  {label}"
            )
        elif args.verbose:
            print(f"ok   {path.name}:{lineno:<5d} {span[0]:4d}..{span[1]:<4d} {label}")
        fits += 1

    for line in overruns:
        print(line)
    print(f"{path.name}: {fits} measured, {len(overruns)} over the screen, "
          f"{len(skipped)} skipped (string built elsewhere)")
    if args.list_skipped:
        print("  skipped: " + ", ".join(str(n) for n in skipped))
    return overruns


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--file", default="src/ui/rg_ui_draw.c",
                        help="renderer to audit (default: %(default)s)")
    parser.add_argument("--all", action="store_true",
                        help="audit every src/ui/*.c renderer")
    parser.add_argument("--string-width", type=int, default=10,
                        help="characters to assume for a %%s (default: %(default)s)")
    parser.add_argument("--list-skipped", action="store_true",
                        help="list the call sites whose string is built elsewhere")
    parser.add_argument("-v", "--verbose", action="store_true",
                        help="also print the call sites that fit")
    args = parser.parse_args(argv)

    if args.all:
        paths = sorted((ROOT / "src/ui").glob("*.c"))
    else:
        paths = [ROOT / args.file]

    total = 0
    for path in paths:
        if not path.exists():
            print(f"{path}: no such file", file=sys.stderr)
            return 2
        total += len(audit(path, args))
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
