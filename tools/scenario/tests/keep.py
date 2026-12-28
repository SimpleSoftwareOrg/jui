#!/usr/bin/env python3
"""tools/scenario/tests/keep.py SECONDS ALIVE RESULT COMMAND...: plays one step for beside.sh and ends with it all that it has started.

A process may take a group or a session of its own (`timeout` and `setsid` do), so no number of a group reaches all that a step started. This one
asks the kernel to become the parent of each descendant whose own parent has ended, and ends its children until it has none.
A child's number stays its own until its parent has waited for it, and here only `ended` waits; so no signal can reach a process of somebody else.
COMMAND may take SECONDS. ALIVE is a descriptor whose other end only self_test.sh holds: when that is gone, by whatever signal, all of it ends.
RESULT is written whole or not at all: one line, the exit code of COMMAND (128 and the signal's number; `late` after SECONDS) and the seconds.
When this process itself is killed, the step is red and its own process ends too, but what that one started may be left.
Exit 0: RESULT is written; 75: self_test.sh is gone.
"""
import ctypes
import os
import select
import signal
import subprocess
import sys
import time

PR_SET_PDEATHSIG, PR_SET_CHILD_SUBREAPER = 1, 36


def end(pid):
    """The only place that sends a signal: 0, 1 and below would be a group, the first process, or everybody."""
    if type(pid) is not int or pid <= 1:
        raise ValueError(f'{pid!r} is no process to end')
    os.kill(pid, signal.SIGKILL)


def ended(wait):
    """The number and status of a child that has ended, (0, 0) when none has; from here on the number is nobody's."""
    return os.waitpid(-1, 0 if wait else os.WNOHANG)


def children():
    me, found = os.getpid(), []
    for name in filter(str.isdigit, os.listdir('/proc')):
        try:
            with open(f'/proc/{name}/stat', 'rb') as file:
                parent = int(file.read().rpartition(b')')[2].split()[1])
        except (FileNotFoundError, ProcessLookupError):
            continue  # it has ended, so it was no child of ours
        if parent == me:
            found.append(int(name))
    return found


def end_all():
    """A child that is ended hands its own children to us, so this goes on until there is none."""
    while True:
        try:
            if ended(wait=False)[0]:
                continue
            for pid in children():
                end(pid)
            ended(wait=True)
        except ChildProcessError:
            return


def main(seconds, alive, result, *command):
    alive = int(alive)
    gone = lambda: bool(select.select([alive], [], [], 0)[0])
    os.setsid()  # what ends the group of the caller must not end this one
    prctl = ctypes.CDLL(None, use_errno=True).prctl
    if prctl(PR_SET_CHILD_SUBREAPER, 1, 0, 0, 0) != 0:
        raise OSError(ctypes.get_errno(), 'PR_SET_CHILD_SUBREAPER')
    before = {each: signal.signal(each, signal.SIG_IGN) for each in (signal.SIGTERM, signal.SIGHUP)}
    woken, wake = os.pipe()
    os.set_blocking(wake, False)
    signal.set_wakeup_fd(wake, warn_on_full_buffer=False)
    signal.signal(signal.SIGCHLD, lambda *_: None)

    def in_the_step():
        prctl(PR_SET_PDEATHSIG, signal.SIGKILL, 0, 0, 0)
        for each, how in before.items():
            signal.signal(each, how)

    if gone():
        return 75
    began, code = time.monotonic(), None
    step = subprocess.Popen(command, start_new_session=True, preexec_fn=in_the_step)  # it gets no descriptor of ours but 0, 1 and 2
    while code is None:
        left = began + int(seconds) - time.monotonic()
        if left <= 0:
            code = 'late'
            break
        ready = select.select([alive, woken], [], [], left)[0]
        if alive in ready:
            end_all()
            return 75
        if woken in ready:
            os.read(woken, 4096)
        while code is None:
            pid, status = ended(wait=False)
            if pid == 0:
                break
            if pid == step.pid:
                code = os.WEXITSTATUS(status) if os.WIFEXITED(status) else 128 + os.WTERMSIG(status)
    took = int(time.monotonic() - began)
    end_all()
    with open(f'{result}.new', 'w', encoding='ascii') as file:
        file.write(f'{code} {took}\n')
    os.replace(f'{result}.new', result)
    return 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
