# ARM64 QNX entropy comparison

This isolated fixture tests the same pinned getrandom sources as Nitro Forge #182. It does not depend on Forge. Keep the original forge-rust-toolchain fixture and its local patch as the baseline.

Run from this directory with Rust 1.101.0 and rust-src installed.

```sh
cargo test --locked
RUSTC_BOOTSTRAP=1 cargo build --release --locked --lib -Zbuild-std=core --target aarch64-unknown-qnx
```

For the executable, source the SDP 8 environment, select the ARM64 qcc linker as in the [baseline instructions](../../../docs/native-modules/forge-rust-qnx.md) and run

```sh
RUSTC_BOOTSTRAP=1 cargo build --release --locked -Zbuild-std=std,panic_abort --target aarch64-unknown-qnx
```

Run target/aarch64-unknown-qnx/release/arm64-entropy-probe on the same Pi 400 image as the baseline. Require exit 0 and `QNX_PORTS_OK backends=2 thread=42`. Repeat on R1. Both reads must succeed. The probe does not assess randomness quality. Record the image, compiler and both results before retiring the earlier patch.
