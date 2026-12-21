<!-- gourd:begin -->
Rules for everything under docs/:
- Current-state docs (docs/wiki, docs/architecture) are read by people. Write and update them with the gourd-docs skill.
- The wiki explains the whole project as it is today, starting at docs/wiki/README.md; architecture pages state one design each. Every plan's "## Wiki" section lists the pages its change touches.
- Before handing back, run the humanizer skill (.agents/skills/humanizer/SKILL.md) over every current-state page you wrote or changed, and over README files. Keep every fact, command and path; change only how it reads.
- ADRs and plans follow .gourd/guides/writing.md; run humanizer on them too when they will be shared outside the team.
<!-- gourd:end -->
