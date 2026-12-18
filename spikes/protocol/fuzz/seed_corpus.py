import hashlib
import json
import pathlib
import sys

import yaml

MESSAGE_KINDS = ("createSurface", "updateComponents", "updateDataModel", "deleteSurface", "callRendererFunction")


def emit(output_dir, text, strict):
    data = bytes([strict]) + text.encode()
    (output_dir / hashlib.sha1(data).hexdigest()[:16]).write_bytes(data)


def find_messages(value):
    if isinstance(value, dict):
        if any(kind in value for kind in MESSAGE_KINDS):
            yield value
            return
        for item in value.values():
            yield from find_messages(item)
    elif isinstance(value, list):
        for item in value:
            yield from find_messages(item)


def main():
    a2ui_dir, messages_dir, output_dir = (pathlib.Path(argument) for argument in sys.argv[1:4])
    output_dir.mkdir(parents=True, exist_ok=True)
    for path in sorted(messages_dir.glob("*.jsonl")):
        text = path.read_text()
        emit(output_dir, text, 0)
        emit(output_dir, text, 3)
        for line in text.splitlines():
            emit(output_dir, line + "\n", 1)
    for path in sorted((a2ui_dir / "conformance" / "core").glob("*.yaml")):
        for case in yaml.safe_load(path.read_text()) or []:
            messages = list(find_messages(case)) if isinstance(case, dict) else []
            if messages:
                strict = 1 if case.get("strictMode") else 0
                text = "\n".join(json.dumps(message) for message in messages) + "\n"
                emit(output_dir, text, strict)
                emit(output_dir, text, strict | 2)


if __name__ == "__main__":
    main()
