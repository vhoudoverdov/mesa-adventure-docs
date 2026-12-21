---
name: docupdate
description: >-
  Synchronize mesa-adventure-docs with important and worthwhile changes in
  mesa-adventure since the last synced baseline: run tools/check_drift.py,
  sync mirrored skills, update affected handbook chapters/README/AGENTS
  baseline, verify zero drift (--fail-on-drift), and ship via prm.
---

# `docupdate` — Incremental `mesa-adventure-docs` Sync & PR Workflow

Use this skill whenever the user explicitly asks to run `docupdate` or sync/update `mesa-adventure-docs` with recent changes in `mesa-adventure`.

## 0. Boundaries & Guardrails
- **Explicit Trigger Only:** Never run this workflow proactively during routine `mesa-adventure` feature work.
- **`../mesa-adventure` Is Read-Only:** Never modify, stage, commit, or revert files inside `../mesa-adventure` while syncing docs. Document committed `main` changes by default unless the user explicitly asks to include uncommitted work.
- **Preserve `refactor/`:** Do not touch `mesa-adventure-docs/refactor/` unless explicitly asked.
- **Diagrams Are Ad-Hoc:** Only run `tools/generate_diagrams.py` if explicitly requested or if major architectural boundaries, combat/zone pipelines, or economy baselines changed.
- **Shell & Python:** Windows PowerShell 5.1 (`;`, never `&&`/`||`). Always invoke Python from `mesa-adventure-docs` via `..\mesa-adventure\.venv\Scripts\python.exe`.

---

## 1. Run the Drift Auditor (`tools/check_drift.py`)
From `c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure-docs`, run the zero-maintenance drift auditor:

```powershell
cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure-docs; ..\mesa-adventure\.venv\Scripts\python.exe tools\check_drift.py
```

Review every section reported:
1. **Git delta** since `Last Synced mesa-adventure Commit` in `mesa-adventure-docs/AGENTS.md`.
2. **Affected chapters** auto-mapped from the Step 2 table in `mesa-adventure-docs/AGENTS.md`.
3. **Live vs. documented counts** (monsters, spells, catalog/all items, biomes, headless unit tests).
4. **`AGENTS.md` index self-audit** (new unindexed modules or dead/renamed paths in the mapping table).
5. **Skills mirror parity** (`../.agents/skills/` vs. `mesa-adventure-docs/skills/`). If skills drifted, sync them:
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure-docs; ..\mesa-adventure\.venv\Scripts\python.exe tools\check_drift.py --sync-skills
   ```
6. **Diagram freshness** (only refresh if major architecture/economy baselines shifted or the user requested it).

If there are no worthwhile changes and zero drift, report that the handbook is already up to date and stop.

---

## 2. Inspect Source Changes & Filter for Worthwhile Updates
Never rely on commit messages alone. Inspect the actual commits and changed files in `../mesa-adventure`:

```powershell
$base = "<baseline-sha>"  # from mesa-adventure-docs/AGENTS.md Section 2
git -C c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure log --oneline "$base..HEAD"
git -C c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure diff --stat "$base..HEAD"
```

Read only the relevant slices of changed modules (`git -C ..\mesa-adventure show <sha>` or targeted `read_file` ranges) to verify exact class/field names, defaults, and signatures.

**What to document:**
- New or changed gameplay systems, monsters, bosses, spells, items, affixes, professions, biomes, dungeons, interiors, UI modals/HUD features, emergence loops, slash commands, CLI flags, or simulators.
- Changed architectural invariants, base-class hooks, persistence schemas, or manual `"How to Add a New ..."` cookbook steps.
- Updated authoritative catalog/test counts.

**What to skip:**
- Trivial formatting tweaks, private helper renames, or micro-refactors that do not change architecture, behavior, invariants, counts, or extension recipes.

---

## 3. Update Chapters, `README.md`, & `AGENTS.md`
Follow `mesa-adventure-docs/AGENTS.md` Steps 2–5:
1. **Update affected chapters (`01`–`08`):** Keep descriptions concise, accurate to live source definitions, and aligned with the pure-Python vs. Ursina layer boundary (`1u ≈ 1m`, `0° = +Z` North, `+90° = +X` East, `0–255` RGB via `color.rgba32`, currency in copper). Quote Mermaid labels containing parentheses or special characters.
2. **Update cookbooks & pitfalls** in any chapter whose extension steps changed.
3. **Sync `README.md`:** Update Quick Navigation summaries, live catalog/test counts, and CLI cheat sheet if any changed.
4. **Update `mesa-adventure-docs/AGENTS.md`:**
   - Fix any unindexed or dead module paths flagged by `check_drift.py` in the Step 2 mapping table.
   - Advance **Section 2 (`Current Handbook Baseline`)** to the newly synced `../mesa-adventure` `HEAD` SHA, PR `#`, date, and concise summary (including updated live counts).

---

## 4. Verify Zero Drift
Re-run the drift auditor with `--fail-on-drift` before committing:

```powershell
cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure-docs; ..\mesa-adventure\.venv\Scripts\python.exe tools\check_drift.py --fail-on-drift
```

Confirm exit code `0` (all counts, baseline SHA, `AGENTS.md` module index, and skills mirror in sync). Skip `mesa-adventure` Python unit/smoke tests when only `mesa-adventure-docs` files changed.

---

## 5. Ship via `prm` (`mesa-adventure-docs`)
Follow [`../prm/SKILL.md`](../prm/SKILL.md) for `vhoudoverdov/mesa-adventure-docs` (never commit directly to `main`):

```powershell
cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure-docs
$branch = "docs/<slug>"
git checkout -b $branch; git add -A; git commit -m "docs: <concise summary>"; git push -u origin $branch
$prBody = "## Summary`n- ...`n`n## Verification`n- tools/check_drift.py --fail-on-drift: passed (zero drift)"
gh pr create --base main --head $branch --title "docs: <PR Title>" --body $prBody
gh pr merge $branch --squash --delete-branch
git checkout main; git pull --ff-only origin main; git rev-parse --short HEAD
```

## 6. Report
Share the PR URL, squash-merge commit SHA on `main`, updated chapters/files, `check_drift.py --fail-on-drift` result, and the new `mesa-adventure` baseline SHA with the user.
