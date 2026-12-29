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
Run the pre-PR pipeline in [run-tests](../run-tests/SKILL.md) §2 and confirm every step reports `OK` before creating a branch (skip it if only `mesa-adventure-docs` was modified).

**Skip if already verified:** if `tests/test_mesa.py` and `tests/test_smoke.py` (and the Wiki export, when needed) were run and passed directly before `prm` was initiated, with no code changes since, do **not** run them again. Go straight to section 2 and cite those earlier results in the PR's Verification section. Re-run only if files changed after that run or the earlier results are uncertain.

## 2. Branch, Commit & Push
- Never commit directly to `main`. Create a descriptive branch (`feat/<slug>`, `fix/<slug>`, or `docs/<slug>`), stage all intended changes, commit, and push with `-u origin <branch>`:
  ```powershell
  git checkout -b feat/<slug>; git add -A; git commit -m "feat: <concise summary>"; git push -u origin feat/<slug>
  ```

## 3. Open PR, Squash-Merge & Clean Up
Use the installed `gh` CLI, authenticated as `vhoudoverdov` (check with `gh auth status`):

```powershell
$branch = "feat/<slug>"
$prBody = "## Summary`n- ...`n`n## Verification`n- tests/test_mesa.py: passed`n- tests/test_smoke.py: passed"
gh pr create --base main --head $branch --title "<PR Title>" --body $prBody
gh pr merge $branch --squash --delete-branch
git checkout main; git pull --ff-only origin main; git rev-parse --short HEAD
```

## 4. Report
Share the PR URL, merge commit SHA, and test verification summary with the user.