# Tablet input on the Qt Quick host

Enable `RNQNX_ENABLE_TABLET_INPUT` only on a Qt build with tablet events and
a platform plugin that delivers them. The default is off. The playground
retains the binding while its JS host lives. The dispatcher uses a weak
reference to that binding. No system-wide pen log or hardware serial number
is exposed.

Mount a childless React Native View with `collapsable={false}` and
`nativeID="rnqnx-tablet-surface"`. Listen for `rnqnxTablet` on the React
Native DeviceEventEmitter. Filter on the current view's numeric Fabric tag
and remove the subscription on unmount. Other targets retain Qt's normal
event handling. This string identifies a capability and is not a unique
view identifier.

| Field                | Meaning                                                          |
| -------------------- | ---------------------------------------------------------------- |
| target               | React tag hit at press, retained until up or cancel              |
| phase                | hover, hover-exit, down, move, up, cancel                        |
| pointerId, kind      | -2 and pen, one active stylus per host window                    |
| x, y                 | Target-local layout coordinates, possibly outside during capture |
| pressure             | Normalized 0 through 1 or null                                   |
| tiltX, tiltY         | Degrees from the surface normal or null independently            |
| buttons, timestampMs | Qt button mask and input timestamp in milliseconds               |

Missing or out-of-range axes report null. Zero is a valid measurement.
Hover exit and cancellation repeat the last sample. Release carries the
actual final position. The host never extrapolates future samples. It
cannot recover hardware axes if the platform sends only mouse events.

## Verification

Compile `tests/cpp/QtTabletInputTest.cpp` as a C++20 program with
`vnext/include` on the include path and Qt6 Gui and Core linked. It creates
synthetic Qt tablet events and checks axis availability, target transitions
and cancellation. It cannot verify platform input or the JS bridge.

On a tablet-capable host draw over two adjacent surfaces, leave the
original bounds before releasing, withdraw the pen while hovering, then
switch windows mid-stroke. Confirm no duplicate mouse stroke, no stale
target and a single terminal event for each contact. Test a plain
Pressable outside both surfaces and a pointer-only device as regressions.
Rebuild with the option off to remove the event path.
