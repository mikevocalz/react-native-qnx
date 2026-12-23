# Marathon Threat Model

## Assets
Boot and update integrity; signing keys; credentials and personal data; system and application integrity; peripherals; network identity; availability; safety-relevant functions where present.

## Adversaries
Malicious applications/plugins; compromised dependencies or build systems; remote attackers; malicious peripherals; local unprivileged processes; supply-chain attackers; operator error.

## Attack surfaces
Boot and recovery; update packages; IPC/native bridges; resource managers and drivers; parsers and file imports; networking; Bluetooth/USB/input devices; permissions and sandboxing; debug interfaces; CI and release pipeline.

## Threats and mitigations
- Privilege escalation: least privilege, process isolation, policy tests, negative authorization tests.
- Memory corruption: memory-safe code, compiler hardening, static analysis, sanitizers, fuzzing.
- Malicious IPC: authenticated peers, strict schemas, bounds checks, rate limits, fuzzing.
- Supply-chain compromise: SBOM, pinned dependencies, provenance, secret scanning, signed artifacts.
- Malicious update/downgrade: signed packages and metadata, monotonic versions, rollback protection, recovery tests.
- Credential theft: hardware-backed storage, short-lived credentials, redaction, rotation.
- Denial of service: quotas, timeouts, watchdogs, resource partitioning, graceful recovery.
- Debug exposure: production configuration audit and automated checks.

## Risk process
Score likelihood and impact; record affected targets/versions; assign owner and due date; define compensating controls; add regression tests; independently verify remediation. Revisit after architecture changes, device additions, major dependencies, and incidents.
