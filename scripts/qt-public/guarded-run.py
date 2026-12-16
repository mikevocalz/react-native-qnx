#!/usr/bin/env python3
"""Own one build: Linux uses pidfd session cleanup, or a cgroup v2 leaf where
pidfds are unavailable; Darwin uses group cleanup."""
import datetime
import math
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time


def pidfd_problem():
    """Return why pidfds cannot be used here, or None when they can."""
    if not hasattr(os, 'pidfd_open') or not hasattr(signal, 'pidfd_send_signal'):
        return 'pidfd_open or pidfd_send_signal missing'
    try:
        os.close(os.pidfd_open(os.getpid()))
    except OSError as error:
        return str(error)
    return None


class OwnedCgroup:
    """A cgroup v2 leaf that holds only the guarded build.

    The documented qnx805-build container is x86_64 on an aarch64 Colima VM.
    Its qemu-x86_64 7.0 user-mode emulator returns ENOSYS for pidfd_open, so
    pidfds cannot be used there. A cgroup keeps
    the same guarantee: membership is inherited by every descendant, whatever
    session or process group it moves to, and a frozen member cannot exit, so
    its PID cannot be reused while it is signalled.
    """

    def __init__(self):
        line = next(l for l in Path('/proc/self/cgroup').read_text().splitlines()
                    if l.startswith('0::'))
        parent = Path('/sys/fs/cgroup') / line[3:].lstrip('/')
        self.path = Path(tempfile.mkdtemp(prefix='rnqnx-guard-', dir=parent))
        self._procs = str(self.path / 'cgroup.procs')

    def enter(self):
        # Runs in the child between fork and exec, before it can fork again.
        with open(self._procs, 'w') as procs:
            procs.write('0')

    def _events(self):
        return dict(l.split() for l in (self.path / 'cgroup.events').read_text().splitlines())

    def populated(self):
        return self._events().get('populated') == '1'

    def _wait(self, key, value, timeout):
        deadline = time.monotonic() + timeout
        while self._events().get(key) != value:
            if time.monotonic() >= deadline:
                return False
            time.sleep(0.01)
        return True

    def signal(self, signum):
        if signum == signal.SIGKILL:
            (self.path / 'cgroup.kill').write_text('1')
            return
        (self.path / 'cgroup.freeze').write_text('1')
        try:
            if not self._wait('frozen', '1', 5):
                raise RuntimeError(f'owned cgroup did not freeze: {self.path}')
            for pid in (self.path / 'cgroup.procs').read_text().split():
                try:
                    os.kill(int(pid), signum)
                except ProcessLookupError:
                    pass
        finally:
            (self.path / 'cgroup.freeze').write_text('0')

    def wait_empty(self, timeout):
        return self._wait('populated', '0', timeout)

    def remove(self, log):
        if self.populated():
            log.write(f'GUARD: owned processes outlived the build; cgroup kept at {self.path}\n')
            return
        self.path.rmdir()


def main():
    if len(sys.argv) != 3:
        raise SystemExit('usage: guarded-run.sh <script> <log>')
    minimum = int(os.environ.get('MIN_KB', '1572864'))
    interval = float(os.environ.get('GUARD_INTERVAL_S', '15'))
    grace = float(os.environ.get('GUARD_GRACE_S', '10'))
    path = os.environ.get('GUARD_PATH', '/work')
    if minimum < 0 or not math.isfinite(interval) or interval <= 0 or not math.isfinite(grace) or grace <= 0:
        raise SystemExit('MIN_KB must be nonnegative and guard intervals finite and positive')

    def available():
        info = os.statvfs(path)
        return info.f_bavail * info.f_frsize // 1024

    linux_sessions = sys.platform.startswith('linux')
    owned = None
    if linux_sessions:
        # Refuse Linux builds when no identity-safe cleanup is available.
        problem = pidfd_problem()
        if problem:
            try:
                owned = OwnedCgroup()
            except (OSError, StopIteration) as error:
                raise SystemExit(f'Linux build guard requires usable pidfds ({problem}) '
                                 f'or a writable cgroup v2 ({error})') from error

    with open(sys.argv[2], 'a', buffering=1) as log:
        # Refuse before starting work as well as during the build.
        free = available()
        if free < minimum:
            log.write(f'GUARD: host free {free}KiB < {minimum}KiB; build not started\n')
            if owned is not None:
                owned.remove(log)
            return 99
        child = None
        stopping = False
        pending = []

        def signal_owned_group(signum):
            try:
                os.killpg(child.pid, signum)
            except ProcessLookupError:
                return
            except PermissionError:
                # Darwin can report EPERM for a group containing only zombies.
                # Do not treat EPERM as success while any live member remains.
                # The unreaped leader reserves this PID/PGID during inspection.
                members = subprocess.run(['ps', '-axo', 'pid=,pgid=,stat='],
                                         capture_output=True, text=True, check=True)
                for line in members.stdout.splitlines():
                    fields = line.split()
                    if len(fields) >= 3 and fields[1] == str(child.pid):
                        if not fields[2].startswith('Z'):
                            raise

        def signal_owned_session(signum):
            # Ninja may place commands in additional process groups while they
            # remain in this session. A PID descriptor anchors each inspected
            # process so PID reuse cannot redirect a signal to another build.
            def member(pid):
                try:
                    fields = Path(f'/proc/{pid}/stat').read_text().rsplit(')', 1)[1].split()
                except (FileNotFoundError, ProcessLookupError):
                    return False
                return int(fields[3]) == child.pid and fields[0] != 'Z'

            count = 0
            for entry in Path('/proc').iterdir():
                if not entry.name.isdecimal():
                    continue
                pid = int(entry.name)
                if not member(pid):
                    continue
                try:
                    descriptor = os.pidfd_open(pid)
                except ProcessLookupError:
                    continue
                try:
                    if member(pid):
                        try:
                            signal.pidfd_send_signal(descriptor, signum)
                            count += 1
                        except ProcessLookupError:
                            pass
                finally:
                    os.close(descriptor)
            return count

        def stop():
            nonlocal stopping
            stopping = True
            if owned is not None:
                owned.signal(signal.SIGTERM)
                time.sleep(grace)
                owned.signal(signal.SIGKILL)
                if not owned.wait_empty(max(grace, 1.0) + 5):
                    raise RuntimeError('Owned build cgroup did not empty after SIGKILL')
                child.wait()
                return
            # start_new_session completes before Popen returns. The group ID
            # belongs to this child and its descendants, not another ninja.
            signal_owned_session(signal.SIGTERM) if linux_sessions else signal_owned_group(signal.SIGTERM)
            # Do not reap the leader before the group cleanup: its unreaped
            # PID reserves the group ID while TERM-ignoring descendants exit.
            time.sleep(grace)
            if linux_sessions:
                deadline = time.monotonic() + max(grace, 1.0)
                while signal_owned_session(signal.SIGKILL):
                    if time.monotonic() >= deadline:
                        raise RuntimeError('Owned build session did not stop after SIGKILL')
                    time.sleep(0.01)
            else:
                signal_owned_group(signal.SIGKILL)
            child.wait()

        def interrupted(signum, _frame):
            if stopping:
                return
            if child is None:
                if not pending:
                    pending.append(signum)
                return
            stop()
            raise SystemExit(128 + signum)

        original = {sig: signal.getsignal(sig) for sig in (signal.SIGTERM, signal.SIGINT)}
        signal.signal(signal.SIGTERM, interrupted)
        signal.signal(signal.SIGINT, interrupted)
        try:
            child = subprocess.Popen([sys.argv[1]], stdout=log, stderr=log,
                                     start_new_session=True,
                                     preexec_fn=owned.enter if owned is not None else None)
            if pending:
                interrupted(pending[0], None)
            while child.poll() is None:
                free = available()
                if free < minimum:
                    log.write(f'GUARD: host free {free}KiB < {minimum}KiB; stopping owned build\n')
                    stop()
                    log.write('EXIT=guard-stopped\n')
                    return 99
                time.sleep(interval)
            result = child.returncode
            result = result if result >= 0 else 128 - result
            now = datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')
            log.write(f'EXIT={result} {now}\n')
            return result
        except BaseException:
            if child is not None and child.returncode is None and not stopping:
                stop()
            raise
        finally:
            for sig, handler in original.items():
                signal.signal(sig, handler)
            if owned is not None and (child is None or child.returncode is not None):
                owned.remove(log)


if __name__ == '__main__':
    sys.exit(main())
