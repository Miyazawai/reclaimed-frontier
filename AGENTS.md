# AGENTS.md — 重生荒野（Reclaimed Frontier）

本仓库为独立/小团队打造的 PC 平台 Unreal Engine 5 第一人称写实自然荒野求生无尽沙盒项目（核心设计见 `docs/DESIGN.md`）。

## Agent skills

### Issue tracker

Issues and specs are tracked in GitHub Issues on `Miyazawai/reclaimed-frontier` via the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

Default five canonical Matt Pocock triage labels (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`). See `docs/agents/triage-labels.md`.

### Domain docs

Single-context repo (`GLOSSARY.md` at root + `docs/adr/`). See `docs/agents/domain.md`.

## Coding & Engineering Standards

- **Domain vocabulary first**: Use the canonical terms from `GLOSSARY.md` in code symbols, DataAssets, tests, and GitHub issues. Avoid listed `_Avoid_` aliases.
- **Respect ADRs**: Never violate accepted decisions in `docs/adr/` without flagging the conflict explicitly.
- **Architecture boundary (ADR-0007)**: Keep pure C++20 domain simulation logic decoupled from UE5 rendering/Blueprints so core behaviors remain fast-testable via TDD without launching Unreal Editor.
- **TDD discipline**: Write tests strictly at pre-agreed public seams; test observable behavior, never private implementation details.
