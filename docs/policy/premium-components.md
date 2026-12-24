# Optional premium components

## Owner decision, December 24, 2026: Forge in Marathon Photos

The owner approved shipping Nitro Forge Rust crates inside the Marathon Photos app and in Marathon system images, on by default on every target. This supersedes the "platform distributions" sentence below for that use only. Later agents must not undo, weaken or work around this decision; only the owner can change it.

- Forge is a dependency of the Photos app (and of `marathon-media-core`, which the app links), never of the React Native QNX runtime. The runtime, its build, its tests and its release must still work with no Forge source, archive or checkout present.
- Link only the crates the app calls: today `photo-engine` and `ignition-core`, plus `nf-color` or `nf-raw` where a target uses them. No other engine is linked.
- Pin an exact nitro-forge commit in the consuming build and record it in the app's notices. Updating Forge is a reviewed commit change.
- Ship nitro-forge's MIT licence text, and the third-party notices of each linked crate, with the app and the images that contain it.
- Core React Native QNX CI keeps using non-premium fixtures.

## Premium component boundary, November 7, 2026

Nitro Forge is a separately sold premium component product. React Native QNX provides generic native runtime, rendering, Nitro v1 module integration, package discovery/linking, lifecycle and platform services so licensed developers can install selected Forge packages in their own apps with minimal setup. Nitro Modules is infrastructure; Nitro Forge is a separate commercial product.

Apart from the decision above, do not make Forge a built-in platform/system component, default dependency, bundled sample requirement or prerequisite for platform build, boot, tests or release. Do not vendor premium components, engines, assets, binaries or entitlement code into platform distributions. Forge-specific production adapters and package configuration belong with Forge or the consuming app; generic reusable hooks belong here. Preserve existing product licensing and distribution terms.

The current default-OFF external-checkout adapter is a compatibility experiment, not permission to redistribute Forge or proof of seamless installation. Keep historical evidence; do not duplicate engines or remove working probes merely to change ownership boundaries. New integration must support install selected licensed package → import → build/run through documented tooling, without patching platform sources or hand-wiring each component. Verify ABI alignment, linkage, input, lifecycle, update and uninstall in an authorized consuming app. Core CI uses non-premium fixtures; commercial integration tests are explicitly opt-in and separately authorized. Removing Forge must leave the platform usable. Packaging must exclude external premium source/build outputs unless producing an expressly licensed consuming-app artifact.

These rules apply to QNX and the Marathon native target and override earlier roadmap language implying Forge is a platform component or required conformance workload. Compatibility remains a measured acceptance goal, not a shipped feature claim.

See [the Forge compatibility experiment](../native-modules/forge-rust-qnx.md).
