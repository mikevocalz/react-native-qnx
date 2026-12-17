# Current state

## v1.0.0 released (2026-12-17)

v1.0.0 is released (tag `v1.0.0` on `edb95151`, candidate run 50055752350, 28 of
28 jobs) for React Native 0.88.1 on QNX SDP 8.0.5, qualified on the
Pi 400 custom image. Ten of the eleven gates in the
[readiness record](../releases/v1-readiness.md) passed; the owner waived
`cold-boot` on 2026-12-16, and it is not passed. `pnpm validate:v1` exits 0.
The packages are not on npm: the `@rn-qnx` scope does not exist. Stock Pi 4
QSTI has no result. See the [release notes](../v1/release-notes.md) and
[component support](../component-support.md). Instructions in the dated
sections below to keep PRs draft or gates pending are historical.

## PR 149 native SVG subscription integration (2026-11-17)

The Worklets branch now incorporates actual published Expo `12cae678`, including
SVG `6f40a8d5`. Its optional Reanimated hook supplies the synchronized SVG-interest
seam with the real tag-specific event registry and clears it before proxy reset.
The linked fixture covers late native registration, removal, re-registration,
actual geometry and UI-worklet payloads across three hosts, followed by teardown
with a materialized handler and an admitted pending frame. The original-module
control fails at the expected missing event; its separate direct-run
LeakSanitizer ptrace limitation remains recorded.

All 26 source hashes, three pin/build-input hashes and 25 configuration values
match the provisional candidate. The actual public-parent rebuild passes, then
the two configured Worklets CTests pass in 20.10 seconds. The earlier provisional
pair and original-module control retain their own provenance. Independent source,
metadata and final-parent reviews passed. [Receipt and raw evidence](../validation/pr149-svg-native-interest-2026-11-17.md).

The previous published PR 149 head's successful hosted graph remains separate;
the new head needs its own workflows. General animated SVG props, broader hook
compositions, dedicated JS-thread work, remaining recognizers/layout/scroll and
current combined QNX/device acceptance remain open. Keep all feature defaults
OFF, all eleven release gates pending and the PR draft. The dated sections below
preserve their original scope.

## PR 159 SVG subscription restack (2026-11-17)

PR 159 now incorporates actual published SVG head `6f40a8d5`, including its
native subscription marker, QNX prop transport and optional native-interest
seam. The merge preserves the existing modal behavior, image workers and both
workstreams' evidence. The source and conflict resolutions received independent
review. [Restack receipt](../validation/pr159-svg-interest-restack-2026-11-17.md).

The two affected Expo module/Fabric executables rebuild and pass, with Expo
Image enabled and SVG disabled in this existing Debug graph. The real transport
test, pinned codegen and both TypeScript configurations pass. The prerequisite's
SVG-enabled 49-test graph and 149 pixel comparisons retain their separate
receipt; final merged-head hosted renderer ON/OFF results remain required.

Previous published image head `d50e34d9` completed all 15 workflows and 17 jobs,
including the full hosted JavaScript suites. Its direct and synthetic-merge
checkouts were verified against the same source tree. That result belongs to
the previous head; the successor requires its own workflows. Current QNX
cross-build/runtime attribution, release animation assets and exact-device
acceptance remain missing. Keep the PR draft and all eleven release gates
pending. Dated sections below preserve their original validation scope.

## PR 161 SVG layout subscriptions (2026-11-17)

The native SVG generator retains the existing onSvgLayout subscription marker,
and QNX BaseViewConfig transports it through the real React prop pipeline.
Reporters preserve bounds tracking and only dispatch to React or native
subscribers. Late native registration, removal and callback teardown retain
explicit behavioral coverage. The optional native-interest seam is empty by
default; PR 149 supplies its real Reanimated registry integration.

The reviewed candidate, built in a fresh graph rooted at the published
PR 161 parent, passes **49/49 CTests in 445.87 seconds**, including all 57 QtReactHost cases and all 149 SVG
pixel comparisons. Corpus shards take 5.33, 166.98, 163.61 and 6.21 seconds
under unchanged 300-second limits. The original local heavy-shard comparison
is 199.36 seconds. Source, test object, bundle, original-source controls and
separate lifetime mutation evidence are recorded in the
[subscription receipt](../validation/pr161-svg-layout-interest-2026-11-17.md).

The published parent d3eacc75 passed ten of eleven workflows; its renderer-ON
lane timed out two corpus shards. That failed result is preserved. Follow the
successor's exact hosted checks on [PR 161](https://github.com/mikevocalz/react-native-qnx/pull/161);
local passes do not qualify hosted CI or current QNX execution. A fresh clean
combined QNX build and current-device acceptance remain required. Keep the PR
draft and all eleven release gates pending. The dated sections below retain
their original scope.

## PR 149 final SVG and Expo host integration (2026-11-16; 2026-11-17 UTC)

The Worklets continuation now incorporates published Expo `d50e34d9`, including
SVG `d3eacc75`, while preserving both branches' source and historical receipts.
Independent merge review confirms the Worklets view observers and mount-order
test remain intact alongside the subscribed-layout guards and their regressions.
The integrated build passes, followed by all 23 focused CTests in 95.48 seconds:
62 combined host cases, Expo module/Fabric, real public-library Worklets timing/
pan/teardown, missing-bootstrap rejection, all five playground controls, and
affected gesture, mounting, image and SVG cases. Type, dependency, architecture,
inventory, frame-probe, documentation and formatting checks pass.

The earlier 61/61 Worklets run and 149-case guarded SVG experiment retain their
own source identities. This final merge does not claim a new full corpus run or
full JavaScript-suite pass; the existing Unix-socket `EPERM` limitation remains
recorded. Exact published-head CI and current combined QNX/device acceptance
remain pending. Defaults stay OFF, all eleven release gates stay pending, and
PR 149 stays draft. [Integration commands, hashes and raw logs](../validation/pr149-stack-integration-2026-11-16.md).

## PR 159 image workers and cache lifecycle continuation (2026-11-16; 2026-11-17 UTC)

PR 159 now stacks published SVG prerequisite `d3eacc75`. ImageRef computation,
core image decoding, disk clearing and cache-path lookup use bounded native
workers. Cancelled running work retains admission until it physically finishes;
owner callbacks are released before a successor starts. Separate disk and
memory generations prevent old work from restoring cleared entries, while
active loads still receive pixels. SVG HTTP delivery no longer depends on
cache retention. `configureCache` keeps its synchronous contract.

The real-Hermes Expo module/Fabric candidates pass, with original-source and
mutation controls that fail the intended assertions. The combined standalone
image/cache/queue graph passes 90 QtTest entries under ASan/UBSan; the separate
SVG HTTP receipt passes 21 entries. TypeScript, seven existing router suites,
five affected image/public-entry checks and real QNX/Marathon Metro bundles
pass. The full local JS runner stops at an unchanged Marathon Unix-socket
fixture with `EPERM`; it is not counted as a complete pass. Exact integrated-head
CI and current target qualification remain pending. Broader router prop/RTL/
resize conformance is unchanged, and all eleven release gates stay pending.

After the final SVG merge, the Expo module passes. The Fabric fixture now
explicitly subscribes its existing layout scenario to `onLayout`; the initial
unsubscribed timeout is preserved, and the corrected fixture passes with every
geometry/event assertion and the production listener guard unchanged.

[Worker controls, scope and rollback](../validation/pr159-image-worker-completion-2026-11-17.md),
[fetch admission](../validation/pr159-fetcher-admission-2026-11-16.md),
[callback lifetime](../validation/pr159-callback-lifetime-2026-11-16.md),
[disk epochs](../validation/pr159-disk-clear-epochs-2026-11-16.md) and
[SVG delivery](../validation/pr159-svg-image-delivery-2026-11-16.md) preserve the
source identities, raw logs and independent reviews. No fresh QNX plugin audit,
release animation asset or exact-device evidence is supplied; keep PR 159 draft.

## PR 161 subscribed layout dispatch continuation (2026-11-16)

The Fabric adapter now checks the existing `ViewProps::onLayout` flag before
dispatching layout events on creation or update, matching React Native 0.88.1.
The identical new regression object fails both listener cases with the original
adapter; the guarded copy passes all 57 host cases, including existing public
layout and list tests. Independent source review found no blocking issue.
A paired host profile reduces the Complex-1 mount from 244.5 to 181.2 seconds
without changing Hermes slow debug checks, fixtures, thresholds or timeouts.
All 149 visual comparisons pass; the four original corpus CTests finish in
5.21, 204.75, 232.22 and 6.59 seconds with their 300-second limits unchanged.

The last completed exact hosted head, `3220c8d`, passed ten of eleven workflows:
the renderer-OFF lane passed 14/14 CTests, while renderer-ON passed 47/49 with
two 300-second SVG corpus timeouts. The isolated copied PR 149 host graph
validates the listener correction; it is not an exact PR 161 full-graph result.
The successor needs its own required workflows, a fresh clean combined QNX
build and current-device validation. Keep PR 161 draft and all eleven release
gates pending. [Receipt and evidence](../validation/pr161-layout-dispatch-2026-11-16.md).

## PR 161 retained SVG geometry continuation (2026-11-16)

Published correction `69fa85f` routes retained SVG geometry changes through
outer-root painting and layout invalidation. Two real-window regressions fail
against the original source and pass with the fix, covering nested resize
pixels, live ForeignObject placement and cached bounds. All eight standalone
Qt 6.11.1/Clang 19.1.7 Debug ASan/UBSan CTests pass, with independent source
review. The guide now describes the existing optional QtSvg/plugin staging.

The first published-head checks identified formatting failures. This narrow
documentation follow-up applies the pinned formatter and updates the canonical
handoff; native source and tests are unchanged. Follow-up CI, a fresh clean
combined QNX build and current-device validation remain pending. Keep PR 161
draft and every release gate pending; earlier device receipts do not qualify
this geometry correction. [Receipt and logs](../validation/pr161-geometry-2026-11-16.md).

## PR 149 shutdown follow-up — 2026-11-14

Worklets queue admission and receiver teardown are serialized, and concurrent stop callers wait for one completed join. The integrated branch includes main plus SVG `3b24f5c` and Expo `e032a5b`. Six standalone lifecycle cases pass under ASan/UBSan. With all three integrations enabled, Worklets, Reanimated and Gesture Handler static libraries compile and the integrated host passes 60 QtReactHost cases, including mount ordering and the Expo lifecycle regressions. Ten affected gallery/router/frame suites pass in their shared runner order. Feature switches remain OFF by default. Current QNX cross-build/device evidence is still unavailable; prior Pi results remain historical.
[Shutdown and integration receipt](../validation/pr149-shutdown-2026-11-14.md); [native ON build receipt](../validation/pr149-on-native-build-2026-11-14.md).

## PR 149 frame/mount continuation — 2026-11-13

The Pi now completes the Worklets frame probe and paints intermediate timing pixels. Gesture attachment/routing is repaired; pan moves and springs back on release. Single tap and exclusive double tap now pass on the device. Exact-head CI and review of the later Hermes import remain open.
The Hermes importer now selects the real compiler VM for opt-in Worklets;
configuration/error regressions, real-root cross-build and a lean-file-free
Pi frame probe passed. The importer review reported zero findings.
[Receipt and limits](../validation/pr149-frame-mount-2026-11-13.md).

## PR 159 review follow-up — 2026-11-14

PR 159 combines the image/router/consumer corrections, keyboard/modal fixes, current main and standalone SVG consumer follow-up 3b24f5c. The final full-host source b6bf7eb passes all 59 enabled QtReactHost cases, fails exactly the two intended cases with five original production files, then passes all 59 after restoration. Exact-head hosted CI and current-target qualification remain open.

[Source, commands, hashes, limitations and rollback](../validation/pr159-review-followup-2026-11-14.md). Image results retain source 252b128; full-host results name b6bf7eb and a separate 55-file source inventory. Initial and restored host binaries share SHA-256 55af47f994614c2ca0110e3dd77004822b0c479772631c7afe4fbb2355712cd1. The consumer merge changes no tested source-tree identity. Prior 125-entry Release logs remain preserved with their stale-MOC omission; the corrected 126-entry run executes that disk-clear regression. Host ASan scope and uninstrumented dependencies are stated explicitly.

## PR 159 drawer route and pointer correction — 2026-11-13

The drawer now selects its navigator destination across all Home child tabs.
Native hover/focus decoration no longer obscures the row's input target.
Commit 1f809ce has failing old-source controls, passing JS/type/layout/bundle
checks, 34 QML cases, the native input regression and zero review findings.
Nine physical Pi captures show one selected row across five destinations and
all five Home tabs. The transplanted full host retains two separate failures;
exact-head CI, the clean combined build and owner-tile promotion remain open.
[Evidence, provenance and rollback](../validation/pr159-drawer-route-2026-11-13.md).

## PR 159 drawer selection correction — 2026-11-13

SVG d38097f is stacked into PR 159 with both source/evidence sets preserved.
Dependency/type/docs checks pass; the full local JS runner stops at its Linux-only
consumer-preview test on macOS. PR 161 renderer ON has two complex-corpus timeouts;
merge and clean combined target qualification remain pending.

The owner caught two teal rows after Components → Home. The renderer skipped
transparent background updates, leaving the old selection painted. Commit
cf43271 clears transparent/removed generic View fills; its regression fails
before the fix and all eight adapter cases pass with the isolated delta.
Pi captures now show one teal row for each route, including the final binary/
HBC pair. The independent review's interrupted-swipe issue is also fixed with
Zustand gesture state and three regressions. Final four-file review has zero
findings. Exact-head CI and clean combined qualification remain pending.
[Evidence and rollback](../validation/pr159-drawer-selection-2026-11-13.md).

## PR 159 drawer and module lifetime continuation — 2026-11-13

Committed d257b5a retains one TurboModule per successful host lookup; its forced
GC regression fails without retention and passes after restoration. The same
optimized device bundle now completes its image API sequence. Commit 874ea81
fixes JS drawer swipe reversal with Zustand state and native drawer dynamic
metadata/click transport. Pi captures show hover, keyboard focus and Enter
navigation; the final binary/HBC repeat navigation and image APIs. All 34
standalone QML cases pass in Release and ASan/UBSan. The transplanted Linux host
suite retains two separate failures, so only its lifetime case is qualified.
Inherited cross-build flags/object reuse are corrected in the receipts. CI found cross-test mock caching; the settlement case now runs in a child
process and the four router tests pass in shared-runner order. A fresh
combined build and exact-head CI/review remain required before final promotion.
[Sources, artifacts, limits and rollback](../validation/pr159-drawer-runtime-2026-11-13.md).

## PR 159 fetch worker continuation — 2026-11-13

File/data and disk-cache fetch I/O now run on bounded workers with owner-thread
completion. Fetchers share a network manager; corrupt/oversized cache recovery
and safe bounded redirects have regressions. Six Release native executables
and three ASan/UBSan image executables pass, as does the QNX cross-build and
Pi 400 resize/cache/ImageRef/blurhash check. The initial slice's independent
review has zero findings. Exact-head hosted checks remain required. The standalone image-cache link exposed a missing ImageDecode.cpp source;
that graph is corrected and its clean local loopback test passes. Explicit
cache API and ImageRef decode/hash/encode worker conversion remains open.
[Commands, evidence and rollback](../validation/pr159-image-io-2026-11-13.md).

## PR 159 image device continuation — 2026-11-13

The c2badc4 implementation head passed all hosted checks. On the custom-image
Pi 400, the new Zustand gallery driver shows a second image load after growth
from 20 to 240 pixels, successful cache/ImageRef/blurhash APIs, GIF frame
changes after start and stable pixels after stop. Window size remains 1280x800.
The loader I/O, cache recovery, redirects, navigation and wider conformance
work remains open. This driver needs its own CI and review.
[Evidence and rollback](../validation/pr159-device-image-2026-11-13.md).

## PR 159 image resolution continuation — 2026-11-13

Growing a downscaled still image now schedules an adequate decode, respecting
resource locks and decode options. All 30 native image-item host cases pass;
the growth and initial-decode race controls fail as expected. The review
finding is fixed; new-head CI and target
resize checks remain pending. Other image-loader/navigation gaps stay open.
[Receipt and rollback](../validation/pr159-image-resize-2026-11-13.md).

## PR 161 nested SVG and standalone consumer (2026-11-14)

Published native correction `3324e7c` forwards nested child removal to the
visible root and includes roots nested directly inside other roots in group
bounds. Both new regressions fail against the original source and pass with
the correction. Main integration `446d28f` retains PR 163's transactional
staging and bounded optional QtSvg copies. All 17 staging fixtures pass.

The Linux Qt 6.11.1/GCC 14.2 Debug ASan/UBSan standalone SVG graph passes all
eight CTests after a test-only kernel-size-before-move correction. The
published `13a0e49` head passes all nine hosted workflows, including both full
renderer lanes, 49/49 ON integrated tests and all four corpus shards.

A narrow follow-up ports PR 159's reviewed CLI package copy list and archive
regression so this PR independently ships its SVG resolver and public entry
files in new consumer archives. The original-source assertion fails as
expected; the corrected regression and fresh dual consumer install, QNX
bundle and Marathon bundle pass. The two files match published `f49e61e`
exactly, with independent review. No native source or dependency changes.
The packaging follow-up's exact-head CI, a fresh combined QNX build and
current-device validation remain pending.
Keep PR 161 draft until its required target evidence is available. Historical
Pi receipts below do not validate these new native changes. All release gates
remain pending. [Receipt and logs](../validation/pr161-nested-roots-2026-11-14.md).

## PR 161 cross-build recipe correction — 2026-11-13

The native consumer used inherited Release/O1 flags with selected GCC warning
exceptions; public Qt libraries were O2. Its launcher reused upstream objects
without independently checking flags/header closure, while project sources
were recompiled. Device behavior and hashes stand as scoped evidence. Use a
fresh build without that launcher for final combined qualification.
[Corrected receipt](../validation/pr161-device-gallery-2026-11-13.md).

## PR 161 gallery and target continuation — 2026-11-13

Required checks passed at a52ffff. The current-source Pi run then exposed the
SvgCss root import; it now uses the pinned CSS subpackage and has a failing/
passing Metro regression. The twelve-card gallery renders on the real lean
VM/public QtSvg runtime, including bundled/SVG/HTTPS images and live
ForeignObject input blocking. Circle/group counters and rotation pause pass.
The added nested-invalidation control fails without outward forwarding; all
eight restored native host CTests pass. Prior review threads are resolved.
This follow-up still needs its exact-head checks and independent review.
[Artifacts, element table and rollback](../validation/pr161-device-gallery-2026-11-13.md).

Start with the [2026-11-13 handoff](HANDOFF_2026-11-13.md): it explains how to
load and control the app on the Pi 400, what is merged, and what is open.
The sections below keep their original dates.

## PR 159 build repair — 2026-11-13

The video component row now initializes its optional command handler. Local strict table compilation and JS checks pass; new-head CI and target checks remain pending.
[Commands and limits](../validation/pr159-table-initializer-2026-11-13.md).

## PR 161 corpus continuation — 2026-11-13

PR 161 now isolates large corpus scenes and requires four disjoint CTests. Local packing, type and standalone native checks pass; the new Debug CI result is pending.
[Receipt](../validation/pr161-corpus-shards-2026-11-13.md).

## PR 105 review follow-up — 2026-11-10

The constrained Nitro generator at `c09a5b1` rejects unsupported contracts and
preserves the canonical generated bindings. Its hosted workflows passed;
the local generator, typecheck and installed-source checks passed again.
This follow-up changes documentation and structured evidence only. See
[the candidate receipt](../validation/pr105-merge-readiness-2026-11-10.md).
The historical platform baseline below and the seven original release gates are unchanged. Four owner gates (app identity, window chrome, Expo readiness, updated packages) were added on 2026-11-11 as pending.

Reconciled against `main` at `5f17504` on 2026-11-07. The structured dependency
baseline in [project state](../../.project-state.json) and the
[compatibility matrix](../getting-started/compatibility-matrix.md) are generated
from the package manifests and installed frozen graph. Run `pnpm validate:docs`
to check them; `pnpm docs:sync` updates the generated records after an intentional
change. Evidence is curated separately from dependency versions.

## What has run

| Environment                                                            | Result                                                                                                                    | Evidence                                                                                                      |
| ---------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------- |
| Physical Pi 400, custom BCM2711 image, QNX 8.0.5, Qt 6.12.0 evaluation | Fullscreen 1920×1080 Hello World through React Native, Fabric, Hermes and Qt Quick; synchronous Nitro v1 getter/add proof | [Hello World](../evidence/pi400-hello-world-2026-11-07.txt)                                                   |
| Same physical Pi 400                                                   | Optional Qt/Nitro callbacks, Promises, errors and teardown races                                                          | [Qt dispatcher](../evidence/pi400-nitro-qt-2026-11-07.md)                                                     |
| Same physical Pi 400                                                   | Ten supervised application launch/capture/exit trials and failure controls                                                | [Runtime baseline](../evidence/pi400-runtime-baseline-2026-11-07.md)                                          |
| Same physical Pi 400                                                   | Synthetic Qt input reaches raw Fabric JS callbacks                                                                        | [Input receipt](../evidence/pi400-input-js-2026-11-07.md)                                                     |
| Development host                                                       | Component and prop coverage; full native suite reported 16/16 in the dated receipt                                        | [Support table](../component-support.md), [runtime receipt](../evidence/pi400-runtime-baseline-2026-11-07.md) |

The Pi 400 Nitro device evidence (Hello World getter/add and Qt dispatcher) is for Nitro alpha 105 only; it was not re-run after the 136 re-pin (#119).

These are historical prerequisite results from the cited revisions. A new PR
must attach its own relevant validation. The raw Fabric callback input receipt does not establish USB
keyboard/touch behavior or real React responder behavior; the scoped Pressable
follow-up below covers the latter. Ten application trials do
not establish cold boot. Captures do not measure presentation timing.

## React Pressable responder prerequisite

Synthetic Qt input exercises the real production-bundled React Pressable
and responder path on Pi 400/QNX 8.0.5. The probe caught a stale responder after
unmount: RN's event path skipped cancellation when the native target was gone.
An exact, opt-in RN patch preserves nullable cancellation and error forwarding.
The same executable/HBC passes with the fix and reproduces the remount failure
when only that fix is disabled. Delivery interception also fails as expected;
a subsequent normal run succeeds. Readbacks matched both artifact hashes.

Fresh host graphs passed 23/23 with input/tracing ON and 16/16 with both OFF.
The existing input option stays OFF by default. The continuous Hello World app,
recovery boot and window contract are preserved. This is historical prerequisite
synthetic-input evidence, not validation of this integrated candidate or
physical HID, RNGH or Worklets qualification. See the
[responder receipt](../evidence/pressable-qnx-2026-11-07.md).

## Bounded native tracing prerequisite

The default-OFF trace experiment records actual host evaluation, surface
start/stop and owned queue admission/execution/close with bounded storage,
session-relative monotonic timestamps and explicit drops. Physical Pi 400
application export, protected-file failure, OFF-path capture and traced Nitro
worker/shutdown assertions passed. Host graphs passed 20/20 ON and 18/18 OFF,
followed by 4/4 focused tests after adding queue correlation assertions. See the
[trace receipt](../evidence/pi400-runtime-trace-2026-11-07.md) for exact candidate
identities and flags. The earlier 16/16 host result above remains dated evidence.

These are historical prerequisite native boundary diagnostics, not validation
of this integrated candidate. Input/Fabric/render-loop/presentation markers,
clock alignment, tracing overhead and performance budgets remain open. No
scheduling, boot, graphics or default-window policy changed.

## What still blocks v1

- Graphics starts manually on the Pi 400; recovery boot remains selected.
  Automatic graphics startup is disabled after failed boot tests.
- Stock Pi 4/5 QSTI 0.5.0 build 50 has no equivalent full-runtime receipt.
- Wider component behavior, physical input, IME/accessibility, and lifecycle
  coverage need named target results. See the separate device columns in the
  [support table](../component-support.md).
- Startup-to-first-frame, presented-frame interval and RSS are unmeasured.
- The reviewed baseline (2026-11-07) had hosted CI billing/spending refusals.
  Hosted jobs have run since: [required-checks.md](../releases/required-checks.md)
  records dispatch results, and the required checks `validate`, `image-cache` and
  the two `Qt 6.11 / RN 0.88 / Hermes` jobs ran on PR #149's head before it merged
  into `main` on 2026-11-19 (`gh pr checks 149`: all passed; the `Devin Review`
  check, which is not required, reported "Review skipped: diff exceeds the size
  limit"). Candidate results remain separate from local checks.
- Open-source Qt is the selected path, with no paid-license prerequisite, per
  [ADR-0013](../adr/0013-open-source-qt.md). The older evaluation artifacts expire
  on 17 November 2026; qualify the separate public-source build and its
  accompanying materials through [packaging](../packaging.md).
- The CLI and template are source-checkout tools. npm publication, generic
  Nitrogen QNX generation and a standalone native app template remain open.

The [v1 readiness record](../releases/v1-readiness.md) defines the remaining
acceptance evidence. `pnpm validate:v1` fails while any required gate is open.

## Continue work

Use [the QNX queue](QNX_VALIDATION_QUEUE.md) and
[the delivery plans](../platform-modernization/README.md) for the next runtime
slice. Preserve the existing fullscreen app, manual graphics stack and recovery
boot during bounded tests. Forge is an optional licensed consumer integration;
it is not a core platform dependency or a release gate.

Older statements, toolchains and commands remain in
[the dated handoff history](HISTORY_THROUGH_2026_11_07.md). They are historical
context, not the active support contract.

## PR #111 — Qt v2 CI coverage (2026-11-10)

The implementation candidate is `295f7240099c7371dc8988f4d411b1840888a415`
on `feat/v2-native-qt-apis`. The enabled-input hosted renderer lane now also
enables Qt SVG, motion and graphics; the other lane explicitly keeps all three
OFF. The validator requires the five feature CTests and rejects unexpected
registrations in an OFF lane. Deterministic SVG generation is checked before
the enabled native build. Product feature defaults and native APIs are unchanged.

The orchestration regression reproduced the former missing-test acceptance and
passes after the fix. Typechecking, SVG generation, formatting and documentation
validation pass. New hosted native execution is pending on this candidate; the
prior Linux runtime receipt remains scoped to its cited source. QNX and Marathon
execution for the v2 slice remain unrun. See [the v2 receipt](../v2/validation.md).
This handoff changes only records; implementation/workflow edits are committed
at the candidate above. No release gate is promoted.
