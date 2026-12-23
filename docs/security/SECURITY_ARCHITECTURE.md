# QNX Platform Security Architecture

This architecture applies to the QNX-native layer of Marathon and the React Native QNX integration. It is a target plan, not a claim that every control is implemented or supported on every QNX release, SDP, BSP, or device.

## Trust boundaries
1. Hardware root of trust, boot ROM, firmware, secure boot chain.
2. QNX microkernel and privileged system processes.
3. Resource managers, drivers, filesystem, networking, device services.
4. React Native QNX runtime, native modules, bridge and IPC endpoints.
5. Applications, plugins, downloaded content, external peripherals.

## Required controls
- Minimize the trusted computing base; keep privileged code small and auditable.
- Apply QNX-supported security policies and process abilities; grant only required abilities and resources.
- Run services and resource managers with distinct identities and least privilege.
- Audit IPC for peer authentication, authorization, message-size limits, parser safety, and denial-of-service resistance.
- Enable supported stack protection, fortification, ASLR, and non-executable memory protections.
- Audit mounts, device nodes, ownership, permissions, and production debug access.
- Use secure boot, signed images/updates, anti-rollback, and recovery only where hardware and QNX product support them; record per-board gaps.
- Inventory QNX, SDP/toolchain, BSP, drivers and libraries; map vendor advisories and CVEs to shipped versions.
- Fuzz parsers, IPC protocols, native modules, and device interfaces on supported targets.
- Test watchdogs, resource exhaustion, restart behavior, and fault containment.

## Verification matrix
For each target record QNX version, SDP/toolchain, BSP, boot-chain capabilities, hardware security features, compiler flags, process policies, drivers, update mechanism, and test evidence. No control is marked implemented without proof.
