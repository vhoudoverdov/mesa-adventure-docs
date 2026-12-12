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

1. **If gameplay catalogs, monsters, spells, biomes, items, professions, or 3D visuals changed**, regenerate `wiki/data.json` first so Wiki parity, palette uniqueness, and 3D item connectivity assertions in `test_mesa.py` see your latest changes:
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m wiki.export
   ```
2. **Run the full headless unit & AST static-analysis suite (~4s):**
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m unittest -q -b tests/test_mesa.py
   ```
   *(Covers core gameplay math, AI, combat/spells, item rolls & pinned catalog/vendor counts, professions, save roundtrips, emergence, Wiki checks, and `test_no_undefined_names_across_codebase`.)*
3. **Run the off-screen OpenGL Ursina startup & scene/UI smoke test (~40s):**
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
`gh` CLI is not installed on this machine. Use `git credential fill` + GitHub REST API via PowerShell `Invoke-RestMethod`:

```powershell
$repo = "vhoudoverdov/mesa-adventure"   # or "vhoudoverdov/mesa-adventure-docs"
$branch = "feat/<slug>"
$cred = "protocol=https`nhost=github.com`n`n" | git credential fill
$token = ($cred | Select-String "^password=").ToString().Split("=",2)[1]
$headers = @{
    Authorization = "Bearer $token"
    Accept = "application/vnd.github+json"
    "X-GitHub-Api-Version" = "2022-11-28"
}
$body = @{
    title = "<PR Title>"
    head  = $branch
    base  = "main"
    body  = "## Summary`n- ...`n`n## Verification`n- tests/test_mesa.py: passed`n- tests/test_smoke.py: passed"
} | ConvertTo-Json
$pr = Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/pulls" -Method Post -Headers $headers -Body $body -ContentType "application/json"
Write-Output "PR #$($pr.number): $($pr.html_url)"

$mergeBody = @{ merge_method = "squash" } | ConvertTo-Json
$m = Invoke-RestMethod -Uri "https://api.github.com/repos/$repo/pulls/$($pr.number)/merge" -Method Put -Headers $headers -Body $mergeBody -ContentType "application/json"
Write-Output "Merged: $($m.merged) SHA: $($m.sha)"

git checkout main
git pull --ff-only origin main
git branch -D $branch
git push origin --delete $branch
```

## 4. Report
Share the PR URL, merge commit SHA, and test verification summary with the user.
