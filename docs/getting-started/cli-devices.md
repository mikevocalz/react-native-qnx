# Saved boards: rnqnx devices

```bash
rnqnx devices add pi qnxuser@pi400.local --identity ~/.ssh/pi400
rnqnx runner install --target qnx-aarch64-pi400 --device pi
rnqnx devices check          # Is it reachable, and which runner does it have?
pnpm qnx                     # runs on pi
```

Keeps a board's SSH address, key file and runner directory under a name on your
computer, so `rnqnx run qnx` needs no options. It is what the device list of
`npx expo run:ios --device` gives you for simulators and phones, except that you
add each board: QNX has no standard way to announce one on the network.

| Command                              | Does                                                                   |
| ------------------------------------ | ---------------------------------------------------------------------- |
| `rnqnx devices`                      | lists the boards; `*` marks the default. `--json` for scripts          |
| `rnqnx devices add <name> <address>` | saves one. The first becomes the default; `--default` makes another so |
| `rnqnx devices use <name>`           | changes the default                                                    |
| `rnqnx devices check [<name>]`       | connects, prints the OS and the installed runner's versions            |
| `rnqnx devices remove <name>`        | forgets it; nothing on the board changes                               |

`rnqnx run qnx` picks the board in this order:

1. `--device`, a saved name or `user@host`.
2. `RNQNX_DEVICE`, the same.
3. The saved default, or the only saved board.
4. On a terminal, the one you pick from the list. In a script it stops and names
   the choices.

Options on the command line win over what is saved. The runner is `--runner`,
then the one saved with the board, then `RNQNX_RUNNER_DIR`.

The list is `$XDG_CONFIG_HOME/rnqnx/devices.json` (`~/.config` by default),
readable by you only. It holds addresses and file paths, never a password or a
key. SSH keeps using `BatchMode` and your `known_hosts`, so connect once by hand
to accept a new board's host key.
