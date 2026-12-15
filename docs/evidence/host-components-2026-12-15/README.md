# Three public components in the macOS Qt Quick renderer

On December 15 the QNX Metro public entry, React Native 0.88.1 and a local
macOS arm64 Qt 6.12.0 host rendered [this 640 × 480 frame](frame.png).
The [eight layout callbacks](layout.txt) reported positive sizes. The two
runs produced byte-identical PNGs. Each touchable displayed its own label
at 600 × 50. VirtualizedSectionList displayed two section headers and four
rows in order.

Run from the repo root after installing dependencies and building the host.

```sh
bash scripts/verify-component-host.sh /path/to/rnqnx_playground_host /tmp/rnqnx-host-evidence
```

This run used the existing November 7 host executable with SHA-256
`b0535ccb75ee802821be4c656d686df45715ffa618d35ab069a3aff476523b2d`
and `ASAN_OPTIONS=detect_leaks=0`. The current probe bundle SHA-256 was
`aa168bb9072900194a09e51de14a05339c5f660055e1f30dd69b29f95724a874`.
Qt used the offscreen platform with software rendering. The runner's native
source revision was unavailable. These are partial host results. Press
feedback, list scrolling, recycling, sticky headers and physical input
were outside the test. The Pi 400 has [separate input evidence](../pi400-input-2026-12-15/README.md).
