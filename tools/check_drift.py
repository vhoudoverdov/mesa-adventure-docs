#!/usr/bin/env python3
"""Hands-off, zero-maintenance documentation drift auditor for mesa-adventure-docs.

Reads everything dynamically from existing sources of truth:
  - Baseline commit SHA & file-to-chapter mapping table from AGENTS.md
  - Documented counts from AGENTS.md / README.md
  - Stamped diagram SHAs from diagrams/**/*.svg
  - Live commits, changed files, and headless catalog/test counts from ../mesa-adventure (read-only)
  - Skill mirror parity between ../.agents/skills/ and ./skills/

Pure Python stdlib — zero external dependencies. Never modifies ../mesa-adventure.

Usage (PowerShell 5.1, from mesa-adventure-docs root):
    ..\\mesa-adventure\\.venv\\Scripts\\python.exe tools\\check_drift.py
    ..\\mesa-adventure\\.venv\\Scripts\\python.exe tools\\check_drift.py --json
    ..\\mesa-adventure\\.venv\\Scripts\\python.exe tools\\check_drift.py --sync-skills
"""
from __future__ import annotations

import argparse
import fnmatch
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import unittest
from pathlib import Path
from typing import Any


DOCS_REPO = Path(__file__).resolve().parent.parent
DEFAULT_GAME_REPO = DOCS_REPO.parent / "mesa-adventure"
DEFAULT_WORKSPACE_SKILLS = DOCS_REPO.parent / ".agents" / "skills"


# ---------------------------------------------------------------------------
# Git helpers (strictly read-only)
# ---------------------------------------------------------------------------

def _git(repo: Path, *args: str) -> tuple[int, str]:
    try:
        res = subprocess.run(
            ["git", "-C", str(repo), *args],
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=15,
        )
        return res.returncode, res.stdout.strip()
    except Exception as exc:
        return 1, str(exc)


# ---------------------------------------------------------------------------
# Dynamic parsers for AGENTS.md, README.md, and diagrams/
# ---------------------------------------------------------------------------

def parse_baseline_sha(agents_text: str) -> str | None:
    m = re.search(
        r"Last\s+Synced\s+`?mesa-adventure`?\s+Commit:\*?\*?\s*`([0-9a-f]{7,40})`",
        agents_text,
        re.IGNORECASE,
    )
    return m.group(1) if m else None


def parse_chapter_mapping(agents_text: str) -> tuple[list[tuple[str, list[str]]], list[tuple[str, str]]]:
    """Parse the Step 2 Markdown table in AGENTS.md.

    Returns:
      - mapping: [(chapter, [match_patterns])]
      - explicit_paths: [(chapter, literal_path)] for dead-path auditing
    """
    mapping: list[tuple[str, list[str]]] = []
    explicit_paths: list[tuple[str, str]] = []
    in_table = False
    for line in agents_text.splitlines():
        stripped = line.strip()
        if stripped.startswith("|") and "Source Paths" in stripped and "Target Doc" in stripped:
            in_table = True
            continue
        if in_table:
            if not stripped.startswith("|"):
                if mapping:
                    break
                continue
            if re.match(r"^\|\s*:?-{2,}", stripped):
                continue
            cols = [c.strip() for c in stripped.strip("|").split("|")]
            if len(cols) < 2:
                continue
            src_col, doc_col = cols[0], cols[1]
            doc_match = re.search(r"`([^`]+\.md)`", doc_col)
            if not doc_match:
                continue
            chapter = doc_match.group(1)
            raw_tokens = re.findall(r"`([^`]+)`", src_col)
            patterns: list[str] = []
            last_dir = ""
            for tok in raw_tokens:
                tok = tok.strip()
                if not tok or " " in tok:
                    continue
                if "/" in tok:
                    last_dir = tok.split("/", 1)[0]
                    if tok.endswith("/"):
                        patterns.append(tok + "**")
                        patterns.append(tok + "*")
                    else:
                        patterns.append(tok)
                        if not any(ch in tok for ch in "*?["):
                            explicit_paths.append((chapter, tok))
                elif tok.endswith(".py"):
                    if last_dir:
                        patterns.append(f"{last_dir}/{tok}")
                        patterns.append(f"{last_dir}/**/{tok}")
                    else:
                        patterns.append(tok)
                        if not any(ch in tok for ch in "*?["):
                            explicit_paths.append((chapter, tok))
                elif last_dir:
                    # Bare module name mentioned inside parentheses, e.g. `shield_catalog`
                    patterns.append(f"{last_dir}/{tok}.py")
                    patterns.append(f"{last_dir}/**/{tok}.py")
            if patterns:
                mapping.append((chapter, patterns))
    return mapping, explicit_paths


def _matches_pattern(rel_path: str, pattern: str) -> bool:
    rel = rel_path.replace("\\", "/")
    pat = pattern.replace("\\", "/")
    if fnmatch.fnmatch(rel, pat):
        return True
    # Treat `dir/*.py` as also matching nested modules under `dir/` (e.g., assets/monsters/visuals/*.py)
    if pat.endswith("/*.py"):
        prefix = pat[:-4]  # e.g. "assets/monsters/"
        if rel.startswith(prefix) and rel.endswith(".py"):
            return True
    if "/**/" in pat:
        head, tail = pat.split("/**/", 1)
        if rel.startswith(head + "/") and fnmatch.fnmatch(rel.rsplit("/", 1)[-1], tail):
            return True
    return False


def map_files_to_chapters(
    changed_files: list[str],
    mapping: list[tuple[str, list[str]]],
) -> tuple[dict[str, list[str]], list[str]]:
    by_chapter: dict[str, list[str]] = {}
    unmapped: list[str] = []
    for path in changed_files:
        matched_any = False
        for chapter, patterns in mapping:
            if any(_matches_pattern(path, p) for p in patterns):
                by_chapter.setdefault(chapter, []).append(path)
                matched_any = True
        if not matched_any:
            unmapped.append(path)
    return by_chapter, unmapped


def audit_index_health(
    docs_repo: Path,
    game_repo: Path,
    mapping: list[tuple[str, list[str]]],
    explicit_paths: list[tuple[str, str]],
    readme_text: str,
) -> dict[str, Any]:
    """Self-audit AGENTS.md's chapter index against live game files and repo chapters."""
    # 1. All tracked Python modules in ../mesa-adventure not covered by any AGENTS.md row
    unindexed_modules: list[str] = []
    rc_ls, ls_out = _git(game_repo, "ls-files", "*.py")
    if rc_ls == 0:
        all_py = [
            ln.strip()
            for ln in ls_out.splitlines()
            if ln.strip() and not ln.strip().endswith("/__init__.py") and ln.strip() != "__init__.py"
        ]
        _, unindexed_modules = map_files_to_chapters(all_py, mapping)

    # 2. Concrete paths listed in AGENTS.md that no longer exist in ../mesa-adventure
    dead_paths: list[dict[str, str]] = []
    if game_repo.is_dir():
        for chapter, rel_path in explicit_paths:
            if not (game_repo / rel_path).exists():
                dead_paths.append({"chapter": chapter, "path": rel_path})

    # 3. Chapter parity across disk (0*.md), AGENTS.md, README.md, and mkdocs.yml
    disk_chapters = sorted(p.name for p in docs_repo.glob("0*.md"))
    disk_set = set(disk_chapters)
    chapter_re = re.compile(r"\b(0\d-[a-z0-9-]+\.md)\b")

    agents_chapters = {ch for ch, _ in mapping if chapter_re.fullmatch(ch)}
    readme_chapters = set(chapter_re.findall(readme_text))

    mkdocs_path = docs_repo / "mkdocs.yml"
    mkdocs_chapters: set[str] | None = None
    if mkdocs_path.exists():
        mkdocs_chapters = set(chapter_re.findall(mkdocs_path.read_text(encoding="utf-8")))

    parity_issues: dict[str, dict[str, list[str]]] = {}
    targets: list[tuple[str, set[str]]] = [
        ("AGENTS.md", agents_chapters),
        ("README.md", readme_chapters),
    ]
    if mkdocs_chapters is not None:
        targets.append(("mkdocs.yml", mkdocs_chapters))
    for label, found in targets:
        missing = sorted(disk_set - found)
        extra = sorted(found - disk_set)
        if missing or extra:
            parity_issues[label] = {"missing": missing, "extra": extra}

    return {
        "unindexed_modules": sorted(unindexed_modules),
        "dead_paths": dead_paths,
        "chapter_parity_issues": parity_issues,
    }


def parse_documented_counts(agents_text: str, readme_text: str) -> dict[str, int | None]:
    def _first_int(pattern: str, *texts: str) -> int | None:
        for txt in texts:
            m = re.search(pattern, txt, re.IGNORECASE)
            if m:
                return int(m.group(1).replace(",", ""))
        return None

    return {
        "monsters": _first_int(r"\*{0,2}(\d+)\s+(?:monsters|species)\*{0,2}", agents_text, readme_text),
        "spells": _first_int(r"\*{0,2}(\d+)\s+spells\*{0,2}", agents_text, readme_text),
        "catalog_items": _first_int(r"\*{0,2}(\d+)\s+catalog(?:\s+items)?\*{0,2}", agents_text, readme_text),
        "all_items": _first_int(r"\*{0,2}(\d+)\s+(?:all\s+items|total\s+entries)\*{0,2}", agents_text, readme_text),
        "biomes": _first_int(r"\*{0,2}(\d+)(?:-|\s+)biomes?\*{0,2}", readme_text, agents_text),
        "unit_tests": _first_int(r"\*{0,2}(\d+)\s+(?:headless\s+)?unit\s+tests\*{0,2}", agents_text, readme_text),
    }


def query_live_counts(game_repo: Path) -> dict[str, int | str]:
    """Headless, read-only introspection of ../mesa-adventure catalogs and unit test count."""
    results: dict[str, int | str] = {}
    repo_str = str(game_repo.resolve())
    inserted = False
    if repo_str not in sys.path:
        sys.path.insert(0, repo_str)
        inserted = True

    def _probe(key: str, fn) -> None:
        try:
            results[key] = int(fn())
        except Exception as exc:
            results[key] = f"unavailable ({type(exc).__name__}: {exc})"

    _probe("monsters", lambda: len(__import__("assets.monsters", fromlist=["MONSTER_TYPES"]).MONSTER_TYPES))
    _probe("spells", lambda: len(__import__("assets.magic.spells", fromlist=["SPELL_CATALOG"]).SPELL_CATALOG))
    _probe("catalog_items", lambda: len(__import__("assets.items.catalog", fromlist=["ITEM_CATALOG"]).ITEM_CATALOG))
    _probe("all_items", lambda: len(__import__("assets.items.catalog", fromlist=["all_items_catalog"]).all_items_catalog()))
    _probe("biomes", lambda: len(__import__("world.overworld_data", fromlist=["BIOME_IDS"]).BIOME_IDS))

    def _count_tests() -> int:
        # By name, not discover(): test_mesa.load_tests adds nothing when given a discovery pattern.
        suite = unittest.defaultTestLoader.loadTestsFromName("tests.test_mesa")
        return suite.countTestCases()

    _probe("unit_tests", _count_tests)

    if inserted and repo_str in sys.path:
        sys.path.remove(repo_str)
    return results


def inspect_diagram_stamps(docs_repo: Path, game_repo: Path) -> dict[str, Any]:
    diagrams_dir = docs_repo / "diagrams"
    shas: dict[str, list[str]] = {}
    if diagrams_dir.is_dir():
        for svg in sorted(diagrams_dir.rglob("*.svg")):
            try:
                text = svg.read_text(encoding="utf-8", errors="ignore")
            except OSError:
                continue
            m = re.search(r"mesa-adventure@([0-9a-f]{7,40})", text)
            if m:
                shas.setdefault(m.group(1), []).append(svg.relative_to(docs_repo).as_posix())
    if not shas:
        return {"stamped_shas": {}, "commits_behind": None}

    commits_behind: dict[str, int | None] = {}
    for sha in shas:
        rc, out = _git(game_repo, "rev-list", "--count", f"{sha}..HEAD")
        commits_behind[sha] = int(out) if rc == 0 and out.isdigit() else None
    return {"stamped_shas": shas, "commits_behind": commits_behind}


# ---------------------------------------------------------------------------
# Skills mirror parity (../.agents/skills/ <-> ./skills/)
# ---------------------------------------------------------------------------

def _hash_tree(root: Path) -> dict[str, str]:
    hashes: dict[str, str] = {}
    if not root.is_dir():
        return hashes
    for path in sorted(root.rglob("*")):
        if path.is_file() and "__pycache__" not in path.parts:
            rel = path.relative_to(root).as_posix()
            # Normalize CRLF -> LF so line-ending differences don't cause false drift
            raw = path.read_bytes().replace(b"\r\n", b"\n")
            hashes[rel] = hashlib.sha256(raw).hexdigest()
    return hashes


def check_skills_parity(workspace_skills: Path, docs_skills: Path) -> dict[str, Any]:
    if not workspace_skills.is_dir():
        return {"available": False, "added": [], "removed": [], "modified": []}
    ws = _hash_tree(workspace_skills)
    ds = _hash_tree(docs_skills)
    added = sorted(k for k in ws if k not in ds)
    removed = sorted(k for k in ds if k not in ws)
    modified = sorted(k for k in ws if k in ds and ws[k] != ds[k])
    return {
        "available": True,
        "added": added,
        "removed": removed,
        "modified": modified,
    }


def sync_skills_mirror(workspace_skills: Path, docs_skills: Path) -> list[str]:
    actions: list[str] = []
    parity = check_skills_parity(workspace_skills, docs_skills)
    if not parity["available"]:
        return actions
    for rel in parity["added"] + parity["modified"]:
        src = workspace_skills / rel
        dst = docs_skills / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        actions.append(f"copied {rel}")
    for rel in parity["removed"]:
        dst = docs_skills / rel
        if dst.exists():
            dst.unlink()
            actions.append(f"removed {rel}")
    return actions


# ---------------------------------------------------------------------------
# Main audit & formatting
# ---------------------------------------------------------------------------

def run_audit(
    game_repo: Path,
    workspace_skills: Path,
    include_live_counts: bool = True,
) -> dict[str, Any]:
    agents_path = DOCS_REPO / "AGENTS.md"
    readme_path = DOCS_REPO / "README.md"
    agents_text = agents_path.read_text(encoding="utf-8") if agents_path.exists() else ""
    readme_text = readme_path.read_text(encoding="utf-8") if readme_path.exists() else ""

    baseline_sha = parse_baseline_sha(agents_text)
    mapping, explicit_paths = parse_chapter_mapping(agents_text)

    rc_head, head_sha = _git(game_repo, "rev-parse", "--short", "HEAD")
    if rc_head != 0:
        head_sha = "unknown"

    rc_dirty, dirty_out = _git(game_repo, "status", "--short")
    dirty_count = len([ln for ln in dirty_out.splitlines() if ln.strip()]) if rc_dirty == 0 else 0

    commits: list[str] = []
    changed_files: list[str] = []
    baseline_reachable = False
    if baseline_sha and head_sha != "unknown":
        rc_log, log_out = _git(game_repo, "log", "--oneline", f"{baseline_sha}..HEAD")
        if rc_log == 0:
            baseline_reachable = True
            commits = [ln for ln in log_out.splitlines() if ln.strip()]
            rc_diff, diff_out = _git(game_repo, "diff", "--name-only", f"{baseline_sha}..HEAD")
            if rc_diff == 0:
                changed_files = [ln.strip() for ln in diff_out.splitlines() if ln.strip()]

    affected_chapters, unmapped_files = map_files_to_chapters(changed_files, mapping)

    doc_counts = parse_documented_counts(agents_text, readme_text)
    live_counts = query_live_counts(game_repo) if include_live_counts else {}
    count_diffs: dict[str, dict[str, Any]] = {}
    for key, doc_val in doc_counts.items():
        live_val = live_counts.get(key)
        delta: int | None = None
        if isinstance(doc_val, int) and isinstance(live_val, int):
            delta = live_val - doc_val
        count_diffs[key] = {"documented": doc_val, "live": live_val, "delta": delta}

    diagrams_info = inspect_diagram_stamps(DOCS_REPO, game_repo)
    skills_parity = check_skills_parity(workspace_skills, DOCS_REPO / "skills")
    index_health = audit_index_health(DOCS_REPO, game_repo, mapping, explicit_paths, readme_text)

    has_drift = bool(
        commits
        or any(d["delta"] not in (None, 0) for d in count_diffs.values())
        or skills_parity["added"]
        or skills_parity["removed"]
        or skills_parity["modified"]
        or index_health["dead_paths"]
        or index_health["chapter_parity_issues"]
    )

    return {
        "game_repo": str(game_repo),
        "baseline_sha": baseline_sha,
        "baseline_reachable": baseline_reachable,
        "head_sha": head_sha,
        "dirty_working_tree_files": dirty_count,
        "commits_since_baseline": commits,
        "changed_files_count": len(changed_files),
        "affected_chapters": affected_chapters,
        "unmapped_files": unmapped_files,
        "counts": count_diffs,
        "diagrams": diagrams_info,
        "skills_parity": skills_parity,
        "index_health": index_health,
        "has_drift": has_drift,
    }


def format_report(report: dict[str, Any]) -> str:
    lines: list[str] = []
    commits = report["commits_since_baseline"]
    base = report["baseline_sha"] or "unknown"
    head = report["head_sha"]

    lines.append("=== mesa-adventure-docs Drift Audit ===")
    lines.append(f"Baseline (AGENTS.md): {base}  ->  Game HEAD: {head}  ({len(commits)} commit(s) ahead)")
    if report["dirty_working_tree_files"]:
        lines.append(f"Note: ../mesa-adventure has {report['dirty_working_tree_files']} uncommitted file(s) (ignored).")
    if not report["baseline_reachable"] and base != "unknown":
        lines.append("WARNING: Baseline SHA not reachable in ../mesa-adventure.")

    if commits:
        lines.append("\nCommits since last sync:")
        for c in commits[:20]:
            lines.append(f"  - {c}")
        if len(commits) > 20:
            lines.append(f"  ... and {len(commits) - 20} more")

    affected = report["affected_chapters"]
    if affected:
        lines.append("\nAffected Handbook Chapters (mapped from AGENTS.md):")
        for chapter in sorted(affected):
            files = affected[chapter]
            preview = ", ".join(files[:4]) + (f", +{len(files) - 4} more" if len(files) > 4 else "")
            lines.append(f"  - {chapter} ({len(files)} file(s)): {preview}")
    elif commits:
        lines.append("\nAffected Handbook Chapters: none matched (docs/meta-only game commits).")

    unmapped = [f for f in report["unmapped_files"] if f.endswith(".py")]
    if unmapped:
        lines.append("\nUnmapped Python files:")
        for f in unmapped[:10]:
            lines.append(f"  - {f}")

    counts = report["counts"]
    if any(v["live"] is not None for v in counts.values()):
        lines.append("\nLive Catalog & Test Counts vs. Documented:")
        lines.append(f"  {'Metric':<15} {'Docs':>8} {'Live':>8} {'Delta':>8}")
        lines.append(f"  {'-'*15} {'-'*8} {'-'*8} {'-'*8}")
        for key, info in counts.items():
            doc_s = str(info["documented"]) if info["documented"] is not None else "?"
            live_v = info["live"]
            live_s = str(live_v) if isinstance(live_v, int) else "n/a"
            delta = info["delta"]
            delta_s = f"{delta:+d}" if isinstance(delta, int) and delta != 0 else ("0" if delta == 0 else "-")
            lines.append(f"  {key:<15} {doc_s:>8} {live_s:>8} {delta_s:>8}")

    diag = report["diagrams"]
    if diag.get("stamped_shas"):
        lines.append("\nProgrammatic Diagrams (ad-hoc refresh only):")
        for sha, svgs in diag["stamped_shas"].items():
            behind = diag["commits_behind"].get(sha)
            behind_s = f"{behind} commit(s) behind HEAD" if behind is not None else "unknown delta"
            lines.append(f"  - {len(svgs)} SVG(s) stamped at {sha} ({behind_s})")

    sp = report["skills_parity"]
    if sp.get("available"):
        total_sp = len(sp["added"]) + len(sp["removed"]) + len(sp["modified"])
        if total_sp == 0:
            lines.append("\nSkills Mirror (../.agents/skills <-> ./skills): in sync")
        else:
            lines.append(f"\nSkills Mirror Drift ({total_sp} file(s); run with --sync-skills to mirror):")
            for k in sp["added"]:
                lines.append(f"  + {k} (new in workspace)")
            for k in sp["modified"]:
                lines.append(f"  ~ {k} (modified)")
            for k in sp["removed"]:
                lines.append(f"  - {k} (removed from workspace)")

    ih = report.get("index_health", {})
    unindexed = ih.get("unindexed_modules", [])
    dead = ih.get("dead_paths", [])
    parity = ih.get("chapter_parity_issues", {})
    if not unindexed and not dead and not parity:
        lines.append("\nAGENTS.md Index Health: clean (all chapters & tracked modules covered)")
    else:
        lines.append("\nAGENTS.md Index Health:")
        if parity:
            for label, diff in parity.items():
                if diff["missing"]:
                    lines.append(f"  - {label} missing chapters: {', '.join(diff['missing'])}")
                if diff["extra"]:
                    lines.append(f"  - {label} references non-existent chapters: {', '.join(diff['extra'])}")
        if dead:
            lines.append(f"  - Stale/missing paths in AGENTS.md ({len(dead)}):")
            for item in dead:
                lines.append(f"      {item['path']} (in {item['chapter']})")
        if unindexed:
            lines.append(f"  - Unindexed tracked .py modules in ../mesa-adventure ({len(unindexed)}):")
            preview = ", ".join(unindexed[:12]) + (f", +{len(unindexed) - 12} more" if len(unindexed) > 12 else "")
            lines.append(f"      {preview}")

    status = "DRIFT DETECTED (ad-hoc sync optional)" if report["has_drift"] else "IN SYNC"
    lines.append(f"\nStatus: {status}")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Hands-off documentation drift auditor for mesa-adventure-docs."
    )
    parser.add_argument(
        "--game-repo",
        type=Path,
        default=DEFAULT_GAME_REPO,
        help="Path to sibling mesa-adventure repository (read-only).",
    )
    parser.add_argument(
        "--workspace-skills",
        type=Path,
        default=DEFAULT_WORKSPACE_SKILLS,
        help="Path to workspace .agents/skills directory for mirror parity check.",
    )
    parser.add_argument(
        "--no-live-counts",
        action="store_true",
        help="Skip headless Python imports of ../mesa-adventure catalogs/tests.",
    )
    parser.add_argument(
        "--json",
        action="store_true",
        help="Emit machine-readable JSON instead of human summary.",
    )
    parser.add_argument(
        "--sync-skills",
        action="store_true",
        help="Copy drifted workspace skills into ./skills/ before reporting.",
    )
    parser.add_argument(
        "--fail-on-drift",
        action="store_true",
        help="Exit with code 1 if any drift is detected (default: always exit 0).",
    )
    args = parser.parse_args(argv)

    if args.sync_skills:
        actions = sync_skills_mirror(args.workspace_skills, DOCS_REPO / "skills")
        if not args.json and actions:
            print("Synced skills mirror:")
            for act in actions:
                print(f"  - {act}")
            print()

    report = run_audit(
        game_repo=args.game_repo,
        workspace_skills=args.workspace_skills,
        include_live_counts=not args.no_live_counts,
    )

    if args.json:
        print(json.dumps(report, indent=2))
    else:
        print(format_report(report))

    if args.fail_on_drift and report["has_drift"]:
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
