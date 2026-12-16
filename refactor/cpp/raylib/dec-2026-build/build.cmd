@echo off
rem Thin wrapper: build.cmd [-Run] [-Test] [-Smoke] [-Debug]
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
