# MyOSProj consolidated work pack

Use [ARCHITECTURE_ROADMAP.md](ARCHITECTURE_ROADMAP.md) as the master design, [TASK_INDEX.md](TASK_INDEX.md) as the master execution queue and [BASELINE.md](BASELINE.md) as the implementation checkpoint. All tasks are individual Markdown files in `Tasks/`. `task-manifest.json` provides the dependency graph for agent orchestration. Original documents are preserved rather than overwritten.

**Start:** B01, then B02. Run independent ready tasks only after actual prerequisite evidence is available. For a small agent, supply one task file, the short agent contract, the repo checkout and relevant contract section if needed. Do not provide all 162 tickets in one prompt.

Suggested agent prompt:

> Implement only the attached task. Check git HEAD and the named prerequisites. Follow its numbered steps, preserve existing working code, run the acceptance tests, and report exact changed paths, commands, results and remaining blockers. If a prerequisite is missing or a public contract is unresolved, stop and report the blocker. Do not push without approval.

Later Z-series tickets are explicitly planning-only; use them to generate finer implementation tickets before assigning code work. No new features are claimed implemented by this pack.
