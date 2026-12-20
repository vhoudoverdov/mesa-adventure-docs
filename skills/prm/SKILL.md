---
name: prm
description: >-
  Run the full verification, branch, commit, GitHub PR creation, squash-merge,
  main fast-forward, and branch cleanup workflow ("prm") for mesa-adventure or
  mesa-adventure-docs on Windows PowerShell 5.1.
---

# `prm` — Pull Request & Squash-Merge Workflow

Use this workflow whenever the user asks to `prm` changes in `mesa-adventure` (or `mesa-adventure-docs`).

## 1. Pre-Flight Verification (`mesa-adventure`)
Follow [run-tests](../run-tests/SKILL.md) so output stays quiet (`-q -b`) and all related guards pass before creating a branch (skip Python tests if only `mesa-adventure-docs` was modified):

**Skip if already verified:** if `tests/test_mesa.py` and `tests/test_smoke.py` (and the Wiki export, when needed) were run and passed directly before `prm` was initiated, with no code changes since, do **not** run them again. Go straight to section 2 and cite those earlier results in the PR's Verification section. Re-run only if files changed after that run or the earlier results are uncertain.

1. **If gameplay catalogs, monsters, spells, biomes, items, professions, or 3D visuals changed**, regenerate `wiki/data.json` first so Wiki parity, palette uniqueness, and 3D item connectivity assertions in `test_mesa.py` see your latest changes:
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m wiki.export
   ```
2. **Run the full headless unit & AST static-analysis suite (~4s):**
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m unittest -q -b tests/test_mesa.py
   ```
   *(Covers core gameplay math, AI, combat/spells, item rolls & pinned catalog/vendor counts, professions, save roundtrips, emergence, Wiki checks, and `test_no_undefined_names_across_codebase`.)*
3. **Run the off-screen OpenGL Ursina startup & scene/UI smoke test (~15–23s):**
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m unittest -q -b tests/test_smoke.py
   ```
   *(Boots real off-screen `MesaUrsinaApp` to verify overworld chunks, Faire shops & Ctrl-Compare tooltips, 3D viewmodels, roguelike dungeons/elevator/time-magic scenes, and exit modal.)*
4. **If you added or modified a UI modal not yet exercised in `test_smoke.py`**, exercise its `.show()` / `.refresh()` path in an off-screen Ursina check (or extend `tests/test_smoke.py`). Confirm all checks report `OK` before committing.

## 2. Branch, Commit & Push
- Never commit directly to `main`. Create a descriptive feature branch (`feat/<slug>` or `fix/<slug>`), stage all intended changes, commit, and push with `-u origin <branch>`:
  ```powershell
  git checkout -b feat/<slug>; git add -A; git commit -m "feat: <concise summary>"; git push -u origin feat/<slug>
  ```

## 3. Open PR, Squash-Merge & Clean Up
Use the installed `gh` CLI (v2.106+, authenticated as `vhoudoverdov` with `repo`/`workflow` scopes; check with `gh auth status`) — `gh pr create` + `gh pr merge --squash --delete-branch`:

```powershell
$branch = "feat/<slug>"
$prBody = "## Summary`n- ...`n`n## Verification`n- tests/test_mesa.py: passed`n- tests/test_smoke.py: passed"
gh pr create --base main --head $branch --title "<PR Title>" --body $prBody
gh pr merge $branch --squash --delete-branch
git checkout main; git pull --ff-only origin main; git rev-parse --short HEAD
```

*(Note: `gh pr merge --squash --delete-branch` squash-merges the PR, switches back to `main`, fast-forwards `main`, and deletes both the local and remote feature branches. The trailing `git checkout main; git pull --ff-only origin main` is an idempotent safety check.)*

If `gh` is ever unavailable or unauthenticated, fall back to `git credential fill` + GitHub REST API (`POST /repos/<owner>/<repo>/pulls` and `PUT /repos/<owner>/<repo>/pulls/<number>/merge` with `merge_method = "squash"`), then `git checkout main; git pull --ff-only origin main; git branch -D $branch; git push origin --delete $branch`.

## 4. Report
Share the PR URL, merge commit SHA, and test verification summary with the user.