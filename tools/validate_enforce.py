#!/usr/bin/env python3
"""Static safety checks for Enforce Script .c files before PBO packaging.

Catches known Enforce compiler traps without needing the DayZ Workbench:
- Unbalanced braces, parentheses, or square brackets outside strings/comments
- Modulo operator % outside strings/comments (Enforce does not support %)
- Reserved keyword 'owned' used as an identifier
- Unclosed string literals on a line
- Trailing whitespace and non-ASCII characters (prevents invisible smart quotes)
"""

from __future__ import annotations

import argparse
import re
from dataclasses import dataclass
from pathlib import Path


@dataclass
class Issue:
    file: str
    line: int
    code: str
    message: str


def strip_comments_and_strings(line: str, in_block: bool) -> tuple[str, bool, bool]:
    out: list[str] = []
    i = 0
    in_str = False
    unclosed_str = False
    while i < len(line):
        ch = line[i]
        nxt = line[i + 1] if i + 1 < len(line) else ""
        if in_block:
            if ch == "*" and nxt == "/":
                in_block = False
                i += 2
                continue
            i += 1
            continue
        if in_str:
            if ch == "\\":
                i += 2
                continue
            if ch == '"':
                in_str = False
            i += 1
            continue
        if ch == "/" and nxt == "/":
            break
        if ch == "/" and nxt == "*":
            in_block = True
            i += 2
            continue
        if ch == '"':
            in_str = True
            i += 1
            continue
        out.append(ch)
        i += 1
    unclosed_str = in_str
    return "".join(out), in_block, unclosed_str


def validate_source(text: str, name: str = "<memory>") -> list[Issue]:
    issues: list[Issue] = []
    stack: list[tuple[str, int]] = []
    pairs = {"}": "{", ")": "(", "]": "["}
    in_block_comment = False
    stmt_buf = ""

    for lineno, raw in enumerate(text.splitlines(), start=1):
        if any(ord(c) > 127 for c in raw):
            issues.append(Issue(name, lineno, "NON_ASCII", "non-ASCII character in source file"))
        if raw.rstrip() != raw:
            issues.append(Issue(name, lineno, "TRAIL_WS", "trailing whitespace"))

        code, in_block_comment, unclosed_str = strip_comments_and_strings(raw, in_block_comment)
        if unclosed_str:
            issues.append(
                Issue(name, lineno, "UNCLOSED_STR", "unterminated string literal on line")
            )

        if re.search(r"\bowned\s*[=,;)]", code) or re.search(r"\b(owned)\s+\w+\s*[=;]", code):
            issues.append(
                Issue(name, lineno, "RESERVED_OWNED", "owned is reserved in Enforce; use ownItem")
            )

        entity_types = {"EntityAI", "Object", "PlayerBase", "Camera", "Man", "Entity"}
        m_badref = re.match(
            r"^    .*\bref\s+(EntityAI|Object|PlayerBase|Camera|Man|Entity)\b", code
        )
        if m_badref:
            issues.append(
                Issue(
                    name,
                    lineno,
                    "BAD_STRONG_REF_ENTITY",
                    f"{m_badref.group(1)} is an engine entity type and must not use strong ref",
                )
            )
        m_field = re.match(
            r"^    (?:protected\s+|private\s+|public\s+|static\s+)*([A-Z]\w*)\s+\w+\s*(=|;)", code
        )
        if (
            m_field
            and m_field.group(1) not in entity_types
            and "ref " not in code.split(m_field.group(1))[0]
        ):
            issues.append(
                Issue(
                    name,
                    lineno,
                    "MISSING_REF",
                    f"class member '{m_field.group(1)}' needs ref keyword",
                )
            )

        if "%" in code:
            issues.append(
                Issue(name, lineno, "MODULO_OP", "Enforce has no % operator; use modulo helper")
            )

        for ch in code:
            if ch == ";":
                if stmt_buf.count("&&") > 10:
                    issues.append(
                        Issue(
                            name,
                            lineno,
                            "COMPLEX_FORMULA",
                            "statement has >10 && terms; avoid Formula too complex",
                        )
                    )
                stmt_buf = ""
            elif ch in "{}":
                stmt_buf = ""
            else:
                stmt_buf += ch
            if ch in "{([":
                stack.append((ch, lineno))
            elif ch in "}])":
                if not stack or stack[-1][0] != pairs[ch]:
                    issues.append(Issue(name, lineno, "BRACE", f"unmatched '{ch}'"))
                else:
                    stack.pop()

    if in_block_comment:
        issues.append(Issue(name, 0, "UNCLOSED_COMMENT", "unterminated block comment"))
    for ch, ln in stack:
        issues.append(Issue(name, ln, "UNCLOSED_BRACKET", f"unclosed '{ch}' opened here"))
    return issues


def validate_tree(src_dir: Path) -> list[Issue]:
    issues: list[Issue] = []
    files = sorted(src_dir.rglob("*.c"))
    for p in files:
        issues.extend(validate_source(p.read_text(encoding="utf-8"), str(p.relative_to(src_dir))))
    return issues


def main() -> None:
    ap = argparse.ArgumentParser(description="Validate Enforce .c script files")
    ap.add_argument("path", type=Path, help="Directory or single .c file")
    args = ap.parse_args()
    issues = (
        validate_tree(args.path)
        if args.path.is_dir()
        else validate_source(args.path.read_text(encoding="utf-8"), args.path.name)
    )
    for it in issues:
        print(f"{it.file}:{it.line} [{it.code}] {it.message}")
    if issues:
        raise SystemExit(1)
    print("Enforce static validation passed")


if __name__ == "__main__":
    main()
