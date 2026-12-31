# @rn-qnx/react-native-marathon

JavaScript overrides for React Native on the `marathon` Metro platform. The
package is experimental. A native Marathon host is required to run a bundle.

Overrides in `Libraries/`:

| File                                          | Behavior                                                                                                                                                                                                                                                                                                                                                                   |
| --------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `Utilities/Platform.js`                       | `Platform.OS` is `marathon`. Constants come from `globalThis.__RNQNX_PLATFORM_CONSTANTS`; reading them before install throws.                                                                                                                                                                                                                                              |
| `Components/StatusBar/StatusBar.js`           | Records requests, applies nothing. The shell owns system bars. `StatusBar.getRequestedState()` returns the merged request.                                                                                                                                                                                                                                                 |
| `Components/Keyboard/KeyboardAvoidingView.js` | React Native's own `KeyboardAvoidingView`, in place of the QNX stub. The Marathon host emits the keyboard events it reads.                                                                                                                                                                                                                                                 |
| `Linking/Linking.js`                          | No launch URL; `openURL` and `openSettings` reject with a Marathon error until a host module exists.                                                                                                                                                                                                                                                                       |
| `Utilities/BackHandler.js`                    | Listeners run newest first when the host emits `hardwareBackPress` (Marathon-Shell's XF86Back). Inside the shell on the Rabbit R1, `librnqnx-embed` calls `globalThis.__rnqnxHardwareBack` from `rnqnx_embed_hardware_back` and tells the shell whether a listener returned `true`. `exitApp` calls `globalThis.__rnqnxMarathonExitApp`, which the Marathon host installs. |

Any other React Native file resolves to the QNX override of the same path when
one exists. This is source reuse; no QNX binary is shared.

Shell reference: https://github.com/patrickjquinn/Marathon-Shell

StatusBar and Linking stay stubs because the shell has no contract for them. KeyboardAvoidingView follows the keyboard events the host derives from text-input v2; it is tested on the host and in CI, not on a device. The citations are in `docs/marathon/SHELL_CONTRACTS.md` of the repository.
