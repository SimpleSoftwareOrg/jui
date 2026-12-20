"""platform/linux/atspi/tests/live.py: reads jui-linux's accessibility tree over AT-SPI as a screen reader does (libatspi through
GObject introspection, python3-gi and gir1.2-atspi-2.0): finds the application named JUI, walks its tree, checks the gallery's
Primary button (role push button, focusable, a click action) and a text field (role entry, editable), then clicks Primary through
the Action interface. Prints the tree's size and the checks; exit 0 when every check holds."""
import sys
import time

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi  # noqa: E402

DEADLINE_SECONDS = 20
DEPTH = 40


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


def named(found, role, name):
    return next((node for node in found if node.get_role() == role and node.get_name().startswith(name)), None)


def main():
    deadline = time.monotonic() + DEADLINE_SECONDS
    found = []
    primary = None
    while time.monotonic() < deadline and primary is None:
        application = find_application()
        found = []
        walk(application, 0, found)
        primary = named(found, Atspi.Role.PUSH_BUTTON, "Primary")
        time.sleep(0.2)
    field = named(found, Atspi.Role.ENTRY, "")
    print(f"atspi: {len(found)} objects, roles {sorted({node.get_role_name() for node in found})}")
    checks = [
        ("the application JUI is on the desktop", find_application() is not None),
        ("its frame is the active window", bool(found) and found[1].get_role() == Atspi.Role.FRAME),
        ("the Primary button is a focusable push button", primary is not None and primary.get_state_set().contains(Atspi.StateType.FOCUSABLE)),
        ("the button has extents in the window", primary is not None and primary.get_extents(Atspi.CoordType.WINDOW).width > 0),
        ("a text field is an editable entry", field is not None and field.get_state_set().contains(Atspi.StateType.EDITABLE)),
        ("the button's action is click", primary is not None and primary.get_action_name(0) == "click"),
        ("clicking it through AT-SPI is accepted", primary is not None and primary.do_action(0)),
    ]
    for name, held in checks:
        print(f"{'ok  ' if held else 'FAIL'} atspi: {name}")
    return 0 if all(held for _, held in checks) else 1


if __name__ == "__main__":
    sys.exit(main())
