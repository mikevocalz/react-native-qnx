<!-- The report AGENTS.md requires for every PR. Write "n/a" with a reason
rather than deleting a line. Marathon changes: add ?template=marathon.md. -->

## Before / after

What was wrong or missing, and what this change does.

## Architecture boundary

Which layer this touches (Fabric adapter, Qt Quick views, React host, JS
overrides, Metro/Expo/Nitro tooling, docs) and what it leaves alone.

## Evidence

- [ ] Source inspected: pinned upstream or installed header paths cited for every native symbol
- [ ] Changed files listed, generated output committed with its input
- [ ] Skills used, with version or SHA and the decision each changed
- [ ] Commands run, with their real output or a link to the log
- [ ] QNX regression: what was checked, and on what (host, QNX VM or named board)
- [ ] Marathon: checked, or why it is not affected
- [ ] Security and licensing impact
- [ ] Performance budget ([ADR-0025](https://github.com/mikevocalz/react-native-qnx/blob/main/docs/adr/0025-pi400-performance-budgets-proposed.md)) checked, or not affected

| Test | Environment | Command | Result |
| ---- | ----------- | ------- | ------ |
|      |             |         |        |

## Limits, reviewers, next PR and rollback

- Limits and missing proof:
- Reviewer (independent of the author):
- Next PR:
- Rollback:

Leave the PR in draft while a required target or device result is missing.
