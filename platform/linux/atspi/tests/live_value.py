"""platform/linux/atspi/tests/live_value.py: under a private session bus, sets a text field over AT-SPI and checks the value a button's
action sends to the agent: finds the edit screen's text field and Save button, checks the field offers EditableText, sets its text,
reads it back through Text, clicks Save and waits for the action's context in the agent's log. Exit 0 when every check holds."""
import sys
import time

import gi

gi.require_version("Atspi", "2.0")
from gi.repository import Atspi  # noqa: E402

DEADLINE_SECONDS = 20
DEPTH = 40
FIELD = "Type, then undo and redo"
VALUE = "Bus value"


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


def wait_for(name, prefix, role):
    deadline = time.monotonic() + DEADLINE_SECONDS
    found = []
    node = None
    while time.monotonic() < deadline and node is None:
        found = snapshot()
        node = named(found, role, prefix)
        if node is None:
            time.sleep(0.2)
    return found, node


def wait_text(field):
    deadline = time.monotonic() + DEADLINE_SECONDS
    text = ""
    while time.monotonic() < deadline and text != VALUE:
        found = snapshot()
        field = named(found, Atspi.Role.ENTRY, FIELD) or field
        text = Atspi.Text.get_text(field, 0, -1)
        if text != VALUE:
            time.sleep(0.1)
    return text


def wait_action(path):
    deadline = time.monotonic() + DEADLINE_SECONDS
    needle = f'"name":"{VALUE}"'
    while time.monotonic() < deadline:
        with open(path, "r", encoding="utf-8") as log:
            lines = [line for line in log if '"name":"save"' in line]
        if any(needle in line for line in lines):
            return True
        time.sleep(0.1)
    return False


def main():
    log = sys.argv[1]
    found, field = wait_for(FIELD, FIELD, Atspi.Role.ENTRY)
    interfaces = Atspi.Accessible.get_interfaces(field) if field is not None else []
    editable = field is not None and field.get_state_set().contains(Atspi.StateType.EDITABLE)
    save = named(found, Atspi.Role.PUSH_BUTTON, "Save")
    accepted = field is not None and field.set_text_contents(VALUE[:3])
    accepted = accepted and Atspi.EditableText.insert_text(field, 3, VALUE[3:7], 4)
    accepted = accepted and Atspi.EditableText.insert_text(field, 7, VALUE[7:], len(VALUE) - 7)
    clicked = save is not None and save.do_action(0)
    sent = clicked and wait_action(log)
    text = wait_text(field) if accepted else ""
    found = snapshot()
    print(f"atspi-value: {len(found)} objects, field interfaces {interfaces}")
    checks = [
        ("the text field offers EditableText and Text", "EditableText" in interfaces and "Text" in interfaces),
        ("the text field is editable", editable),
        ("SetTextContents and two InsertText in a row are accepted", bool(accepted)),
        ("the field reads back the text set over the bus", text == VALUE),
        ("the Save button's action, asked right after them, carries the whole value", bool(sent)),
    ]
    for name, held in checks:
        print(f"{'ok  ' if held else 'FAIL'} atspi-value: {name}")
    return 0 if all(held for _, held in checks) else 1


if __name__ == "__main__":
    sys.exit(main())
