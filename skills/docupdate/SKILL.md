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

The handbook's own `mesa-adventure-docs/AGENTS.md` is the source of truth for boundaries (§1), the sync baseline (§2), the file-to-chapter map and editing steps (§3), and shipping (§4). Read it first; this skill adds only the run order and the filter for what is worth documenting. Run everything from `mesa-adventure-docs`.

## 1. Run the Drift Auditor
```powershell
..\mesa-adventure\.venv\Scripts\python.exe tools\check_drift.py
```
If skills drifted, re-run with `--sync-skills`. If there are no worthwhile changes, zero drift, and nothing to prune (§3), report that the handbook is up to date and stop.

## 2. Filter for Worthwhile Changes
Read the changed modules, not just commit messages.

**Document:**
- New or changed gameplay systems, content (monsters, spells, items, professions, biomes, dungeons, interiors), UI, emergence loops, slash commands, CLI flags, or simulators.
- Changed architectural invariants, base-class hooks, persistence schemas, or `"How to Add a New ..."` cookbook steps.
- Catalog and test counts.

**Skip:** formatting tweaks, private helper renames, and micro-refactors that change no behavior, invariant, count, or extension recipe.

## 3. Audit Both `AGENTS.md` Files
Audit `..\mesa-adventure\AGENTS.md` and `mesa-adventure-docs\AGENTS.md` for unnecessary verbiage that can be pruned, even when nothing else drifted: duplicated or stale text, detail already covered by a skill, module docstring or handbook chapter, and wordy phrasing. Keep every invariant, command and the sync baseline. Changes to `mesa-adventure\AGENTS.md` ship separately, through [prm](../prm/SKILL.md) in `mesa-adventure`.

## 4. Update, Verify, Ship
1. Follow `AGENTS.md` §3 Steps 2–5 (chapters, cookbooks, `README.md`, baseline).
2. Re-run the auditor with `--fail-on-drift` and confirm exit code `0` before committing.
3. Ship with [prm](../prm/SKILL.md) on a `docs/<slug>` branch.
4. Report the PR URL, merge SHA, updated files, auditor result, and new baseline SHA.
