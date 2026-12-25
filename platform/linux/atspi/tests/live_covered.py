"""platform/linux/atspi/tests/live_covered.py: under a private session bus, presses a button on the overlay screen while a dialog
covers it and again after the dialog is closed: the first DoAction answers false and reaches no agent, the second answers true and
the agent gets the action. Exit 0 when every check holds."""
import sys
import time

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi  # noqa: E402

DEADLINE_SECONDS = 20
DEPTH = 40
UNDER = '"sourceComponentId":"sheet_open"'
SETTLE_SECONDS = 1


def find_application():
    desktop = Atspi.get_desktop(0)
    for index in range(desktop.get_child_count()):
        application = desktop.get_child_at_index(index)
        if application is not None and application.get_name() == "JUI":
            return application
    return None


def walk(node, depth, found):
    if node is None or depth > DEPTH:
        return
    found.append(node)
    for index in range(node.get_child_count()):
        walk(node.get_child_at_index(index), depth + 1, found)


def named(found, role, prefix):
    return next((node for node in found if node.get_role() == role and node.get_name().startswith(prefix)), None)


def snapshot():
    found = []
    walk(find_application(), 0, found)
    return found


def wait_for(prefix, role):
    deadline = time.monotonic() + DEADLINE_SECONDS
    found = []
    node = None
    while time.monotonic() < deadline and node is None:
        found = snapshot()
        node = named(found, role, prefix)
        if node is None:
            time.sleep(0.2)
    return found, node


def received(path):
    with open(path, "r", encoding="utf-8") as log:
        return sum(1 for line in log if UNDER in line)


def wait_more(path, before):
    deadline = time.monotonic() + DEADLINE_SECONDS
    while time.monotonic() < deadline and received(path) <= before:
        time.sleep(0.1)
    return received(path) > before


def wait_gone(name):
    deadline = time.monotonic() + DEADLINE_SECONDS
    found = snapshot()
    while time.monotonic() < deadline and named(found, Atspi.Role.PUSH_BUTTON, name) is not None:
        time.sleep(0.2)
        found = snapshot()
    return found


def report(name, held):
    print(f"{'ok  ' if held else 'FAIL'} atspi-covered: {name}", flush=True)
    return held


def main():
    log = sys.argv[1]
    _, opener = wait_for("Dialog", Atspi.Role.PUSH_BUTTON)
    opened = opener is not None and opener.do_action(0)
    found, keep = wait_for("Keep open", Atspi.Role.PUSH_BUTTON)
    under = named(found, Atspi.Role.PUSH_BUTTON, "Sheet")
    before = received(log)
    held = [report("the dialog opens and offers its buttons", bool(opened) and keep is not None)]
    held.append(report("the button under the dialog answers false", under is not None and not under.do_action(0)))
    time.sleep(SETTLE_SECONDS)
    held.append(report("nothing of it reaches the agent", received(log) == before))
    held.append(report("the dialog closes", keep is not None and bool(keep.do_action(0))))
    under = named(wait_gone("Keep open"), Atspi.Role.PUSH_BUTTON, "Sheet")
    accepted = under is not None and under.do_action(0)
    held.append(report("the same button answers true afterwards", bool(accepted)))
    held.append(report("its action reaches the agent", bool(accepted) and wait_more(log, before)))
    return 0 if all(held) else 1


if __name__ == "__main__":
    sys.exit(main())
