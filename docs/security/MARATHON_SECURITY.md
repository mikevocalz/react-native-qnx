# Marathon Security Policy

Security is a release requirement. Do not knowingly ship unresolved critical or high-severity vulnerabilities. Every finding must be triaged, assigned, tracked, and verified. Exceptions require an owner, rationale, compensating controls, and expiry date.

## Engineering requirements
- Least privilege; minimize privileged code and the trusted computing base.
- Explicit trust boundaries between kernel, drivers, services, IPC, apps, and network interfaces.
- Validate lengths, encodings, paths, handles, messages, and serialized input at every trust boundary.
- Prefer memory-safe languages for new code where platform constraints permit. Harden C/C++ with supported compiler protections, static analysis, sanitizers in test builds, and fuzzing.
- Authenticate and authorize IPC and service operations.
- Encrypt sensitive data in transit and at rest; use hardware-backed secret storage where available.
- Require signed updates, integrity verification, rollback protection where supported, and tested recovery.
- Disable or strongly protect production debug interfaces.
- Maintain release SBOMs and monitor direct and transitive dependencies.
- Sign release artifacts and keep signing keys out of source control.

## Release gates
Critical findings block release. High findings block release unless a formally approved, time-limited exception documents compensating controls. Medium/low findings require an owner, risk record, and remediation target. Scanner success is not proof of absence of vulnerabilities; manual review and threat analysis remain required.

## Required evidence
PRs run available static analysis, secret scanning, dependency review, and tests. Release candidates require SBOMs, artifact signature verification, CVE review, threat-model review, and security regression evidence.

## Reporting and governance
Use GitHub private vulnerability reporting / Security Advisories. Never publish exploit details in public issues. Review policy quarterly and after material architecture changes or incidents. Maintain target-specific evidence; do not mark a control implemented without a configuration artifact or test.
