# Security

| To                                          | Read                                                                   |
| ------------------------------------------- | ---------------------------------------------------------------------- |
| report a vulnerability                      | [SECURITY.md](../../SECURITY.md)                                       |
| see what can go wrong and what to fix first | [THREAT_MODEL.md](THREAT_MODEL.md)                                     |
| see what the app process may touch          | [ADR-0028](../adr/0028-device-access-safety.md)                        |
| check how runners are hosted and attested   | [ADR-0018](../adr/0018-runner-hosting-and-sdp-boundary.md)             |
| see which hardening work is open            | [hardening coverage](../v1/hardening-coverage.md)                      |
| see the QNX production acceptance baseline  | [QNX production baseline](QNX_PRODUCTION_BASELINE.md)                  |
| look up a past dependency fix               | [November 2026](NOVEMBER_2026_NPM_REMEDIATION.md), [braces](braces.md) |

## Release rule

- A critical finding stops a release.
- A high finding stops it too, unless an exception names an owner, the reason,
  what limits the damage meanwhile, and the day it ends.
- Anything lower gets an owner and a date.
- An exception never turns a failed check into a passed one. Release notes list
  the open ones.

## Checks

| Check             | Workflow                                                               | Fails when                                                              | Does not cover                                                |
| ----------------- | ---------------------------------------------------------------------- | ----------------------------------------------------------------------- | ------------------------------------------------------------- |
| Secrets           | [`security.yml`](../../.github/workflows/security.yml)                 | a commit in the branch's history holds a key or token                   | secrets gitleaks has no pattern for                           |
| Advisories        | `security.yml`                                                         | any lockfile, `docs-site` and probes included, has a published advisory | Hermes, Qt, Dawn and other native sources; the SDP            |
| pnpm audit        | [`sdk58-validation.yml`](../../.github/workflows/sdk58-validation.yml) | the main workspace has a moderate or worse advisory                     | `docs-site` and other lockfiles of their own                  |
| CodeQL            | [`codeql.yml`](../../.github/workflows/codeql.yml)                     | never: findings go to the Security tab, and someone has to read them    | QML, generated code, code that needs the QNX headers to parse |
| Workflows         | [`workflow-lint.yml`](../../.github/workflows/workflow-lint.yml)       | an action is not pinned by commit or a token is wider than it needs     | what the scripts themselves do                                |
| Memory errors     | [`host-renderer.yml`](../../.github/workflows/host-renderer.yml)       | a host test trips ASan or UBSan                                         | QNX itself, and inputs no test sends                          |
| Binary hardening  | [`validate-qnx-805-cross.sh`](../../scripts/validate-qnx-805-cross.sh) | qchecksec reports a missing release hardening property                  | Requires licensed SDP host tools; not a board runtime test    |
| Repository health | [`scorecard.yml`](../../.github/workflows/scorecard.yml)               | never: it reports a score                                               | the code                                                      |

The QNX cross-build lane runs the SDP's qchecksec utility against produced
executables. It still does not run the application on a board, apply a production
security policy or fuzz a parser.

The two in `security.yml` by hand, at the versions it pins:

```sh
gitleaks git . --config .gitleaks.toml --log-opts=HEAD --redact
osv-scanner scan source --config=osv-scanner.toml --recursive .
```

**When the advisory check fails.** Update that lockfile and run its tests. If no
fixed version can be used, add the advisory to
[`osv-scanner.toml`](../../osv-scanner.toml) with how the package is used and an
`ignoreUntil` date. A new advisory can fail a pull request that did not cause
it; fix it in a pull request of its own.

## Team

[@mikevocalz](https://github.com/mikevocalz) owns the repository, decides
exceptions and is DRI for every role below until someone else takes one. The
roles come from the [workstream roster](../platform-modernization/ROSTER.md).
**No independent reviewer is named yet.** The last column says what kind of
person to ask; name one in each pull request, and never its author.

| Role                                | DRI         | Owns                                                                        | Threats    | Reviewed by                        |
| ----------------------------------- | ----------- | --------------------------------------------------------------------------- | ---------- | ---------------------------------- |
| QNX systems engineer                | @mikevocalz | security policy, abilities, `native/platform/qnx`, `tools/qnx-winmgr`       | Q1         | IPC/security reviewer              |
| QNX release/toolchain engineer      | @mikevocalz | `cmake/toolchains/`, `scripts/validate-qnx-805-cross.sh`, `scripts/webgpu/` | Q2, Q3     | QNX regression owner               |
| Native memory/media engineer        | @mikevocalz | `vnext/src/views/qt/image/`, `native/qt/svg/`                               | Q2, Q6     | C++ concurrency reviewer           |
| API architect                       | @mikevocalz | network and file policy, `QtWebSocketTransport.cpp`, `QtImageFetcher.cpp`   | Q4, Q6     | Security + native systems reviewer |
| Metro/Expo developer tools engineer | @mikevocalz | `packages/react-native-qnx-cli/`, `QnxDevSupport.cpp`                       | Q5, Q7     | Release lead                       |
| Release/dependency engineer         | @mikevocalz | `.github/`, lockfiles, runner publishing                                    | Q7, Q8, Q9 | Security/QA engineer               |
| Marathon integration engineer       | @mikevocalz | `native/platform/linux-host`, permissions and packaging                     | Q10        | Shell security reviewer            |

### Reference roster

The people and studios whose work sets the bar for each area. **None of them
works on this project, has reviewed it or endorses it.** Read the linked work
before changing the area it covers. QNX's security features have no single
public author, so its own guide is the authority for Q1 and Q3.

**Engineers**

| Who              | Known for                                                                                                                             | Use it for                          |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------- |
| Thomas Nyman     | [OpenSSF compiler hardening guide](https://best.openssf.org/Compiler-Hardening-Guides/Compiler-Options-Hardening-Guide-for-C-and-C++) | Q3, wherever `qcc` is not used      |
| Marc Rousavy     | [Nitro Modules](https://github.com/mrousavy/nitro)                                                                                    | what crosses from JavaScript to C++ |
| Tzvetan Mikov    | [Hermes](https://github.com/facebook/hermes)                                                                                          | what running a bundle can reach     |
| William Woodruff | [zizmor](https://docs.zizmor.sh/)                                                                                                     | anything in `.github/`              |
| Adam Shostack    | [the Four Question Framework](https://shostack.org/files/papers/The_Four_Question_Framework.pdf)                                      | changing the threat model           |

**Designers and usable-security researchers**

| Who                  | Known for                                                                                                   | Use it for                                      |
| -------------------- | ----------------------------------------------------------------------------------------------------------- | ----------------------------------------------- |
| Adrienne Porter Felt | [How to Ask for Permission](https://escholarship.org/uc/item/0zm6t1dg)                                      | any API that ends in a permission prompt        |
| Lorrie Faith Cranor  | [CyLab Usable Privacy and Security Laboratory](https://cups.cs.cmu.edu/)                                    | wording and grouping privacy choices            |
| Ame Elliott          | [Design for security](https://superbloom.design/learning/resources/design-for-security), with Simply Secure | errors that say what was refused and what to do |

**Design agencies**

| Who                                                                  | Use it for                                             |
| -------------------------------------------------------------------- | ------------------------------------------------------ |
| [Superbloom](https://superbloom.design/work), formerly Simply Secure | security and privacy UX research                       |
| [Okthanks](https://okthanks.com/)                                    | testing tools with people for whom a mistake is costly |

**Development and audit agencies**

| Who                                                                         | Use it for                                                                                              |
| --------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------- |
| [KDAB](https://www.kdab.com/expertise/qt/qnx/)                              | Qt on QNX                                                                                               |
| [Margelo](https://margelo.com/)                                             | Nitro and native module boundaries                                                                      |
| [Callstack](https://www.callstack.com/)                                     | React Native build and release                                                                          |
| [Trail of Bits](https://www.trailofbits.com/services/application-security/) | C++ review and fuzzing. Some of its open-source audits are paid for through [OSTIF](https://ostif.org/) |

## Skills

These add to [docs/marathon/SKILLS.md](../marathon/SKILLS.md), and its proof
table is where use gets recorded. Read the `SKILL.md` at the pinned commit
first, because a skill is third-party text that steers an agent.

| When you                              | Skill                                                                                                                                                                                                                                                                                                                                                                                                                                                          | It must leave behind                                    |
| ------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------- |
| add or change a native API            | Margelo [`api-design`](https://github.com/margelo/react-native-skills/blob/1e9e17be6f41c838db472d6a4b943fc26355a3be/skills/api-design/SKILL.md), then [`build-nitro-modules`](https://github.com/margelo/react-native-skills/blob/1e9e17be6f41c838db472d6a4b943fc26355a3be/skills/build-nitro-modules/SKILL.md), then [`cpp`](https://github.com/margelo/react-native-skills/blob/1e9e17be6f41c838db472d6a4b943fc26355a3be/skills/cpp/SKILL.md), in that order | the refused case as a typed error, with a call site     |
| touch QNX code or report a QNX result | [`qnx-native-api`](../../.agents/skills/qnx-native-api/SKILL.md), [`qnx-platform-validation`](../../.agents/skills/qnx-platform-validation/SKILL.md)                                                                                                                                                                                                                                                                                                           | host, VM and board results kept apart                   |
| review C or C++                       | [`c-review`](https://github.com/trailofbits/skills/blob/c8b882174a4a67ef0ff56ea9eb1f02fd62e764e5/plugins/c-review/skills/c-review/SKILL.md)                                                                                                                                                                                                                                                                                                                    | findings with file and line                             |
| review a change to an area above      | [`differential-review`](https://github.com/trailofbits/skills/blob/c8b882174a4a67ef0ff56ea9eb1f02fd62e764e5/plugins/differential-review/skills/differential-review/SKILL.md)                                                                                                                                                                                                                                                                                   | callers affected, tests missing, one attack tried       |
| fuzz the image or SVG code            | [`libfuzzer`](https://github.com/trailofbits/skills/blob/c8b882174a4a67ef0ff56ea9eb1f02fd62e764e5/plugins/testing-handbook-skills/skills/libfuzzer/SKILL.md), [`address-sanitizer`](https://github.com/trailofbits/skills/blob/c8b882174a4a67ef0ff56ea9eb1f02fd62e764e5/plugins/testing-handbook-skills/skills/address-sanitizer/SKILL.md)                                                                                                                     | a target, a corpus and a regression test for each crash |
| add a flag, a default or a fallback   | [`insecure-defaults`](https://github.com/trailofbits/skills/tree/c8b882174a4a67ef0ff56ea9eb1f02fd62e764e5/plugins/insecure-defaults)                                                                                                                                                                                                                                                                                                                           | what happens when it is unset, wrong or fails           |
| triage CodeQL results                 | [`codeql`](https://github.com/trailofbits/skills/blob/c8b882174a4a67ef0ff56ea9eb1f02fd62e764e5/plugins/static-analysis/skills/codeql/SKILL.md)                                                                                                                                                                                                                                                                                                                 | true or false, with the path that shows it              |
| edit a workflow                       | Callstack [`github-actions`](https://github.com/callstackincubator/agent-skills/blob/59e9d17446a248b21d86f078fcd0bd2d36db1ca4/skills/github-actions/SKILL.md)                                                                                                                                                                                                                                                                                                  | permissions per job, actions pinned                     |
| write any of these docs               | [`no-ai-slop`](https://github.com/petergyang/no-ai-slop/blob/000650b156983f5159695b441477f4e63b25dc85/skills/no-ai-slop/SKILL.md)                                                                                                                                                                                                                                                                                                                              | text a stranger can follow                              |

The runtime draws one screen that carries trust: the development client's error
and menu overlay in `QnxDevSupport.cpp`. If a change adds a permission or a
refusal screen, design it in this order before building it: `user-research`,
Mobbin for how shipped systems handle that same screen, `design-system`,
`frontend-design`, `ux-copy`, `accessibility-review`, `design-critique`,
`design-handoff`, then `code-review` to prove that refusing leaves nothing
granted. Apart from Mobbin, those run as Claude plugins, not from a repository
that can be pinned.

## Resources

- QNX 8.0: [System Security Guide](https://qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/about.html), [security policies](https://qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/security_policies.html), [using `secpolgenerate`](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/using_security_policies.html), [abilities](https://qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/abilities_reference.html), [compiler defences](https://qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/compiler_defences.html), [developer checklist](https://qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/developer_checklist.html), [`qchecksec`](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/q/qchecksec.html)
- Advisories to follow: [OSV](https://osv.dev/), [GitHub Advisory Database](https://github.com/advisories), [Qt security advisories](https://wiki.qt.io/List_of_known_vulnerabilities_in_Qt_products)
- Scanner settings: [OSV-Scanner](https://google.github.io/osv-scanner/configuration/), [zizmor's audits](https://docs.zizmor.sh/audits/), [CodeQL for compiled languages](https://docs.github.com/en/code-security/concepts/code-scanning/codeql/codeql-for-compiled-languages)
- Why actions are pinned by commit: [GHSA-69fq-xp46-6x23](https://github.com/aquasecurity/trivy/security/advisories/GHSA-69fq-xp46-6x23), where 76 of 77 `trivy-action` tags were moved to malware
- Attestations: [`gh attestation verify`](https://cli.github.com/manual/gh_attestation_verify)
- Fuzzing C++: [libFuzzer](https://llvm.org/docs/LibFuzzer.html)
