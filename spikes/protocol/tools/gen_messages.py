import copy
import json
import pathlib
import sys

REFERENCE_KEYS = {"child", "children", "componentId", "trigger", "content"}
SURFACE_ID = "bench"
TARGETS = {"1k": 1024, "16k": 16384, "64k": 65536}


def load_examples(examples_dir):
    examples = []
    for path in sorted(pathlib.Path(examples_dir).glob("*.json")):
        document = json.loads(path.read_text())
        components = []
        data = {}
        for message in document.get("messages", []):
            for kind in ("createSurface", "updateComponents"):
                body = message.get(kind, {})
                components.extend(body.get("components", []))
                if kind == "createSurface" and isinstance(body.get("dataModel"), dict):
                    data.update(body["dataModel"])
            update = message.get("updateDataModel")
            if update and update.get("path", "/") in ("/", "") and isinstance(update.get("value"), dict):
                data.update(update["value"])
        unique = {}
        for component in components:
            unique[component["id"]] = component
        if unique:
            examples.append((path.stem, list(unique.values()), data))
    return examples


def rename_references(value, mapping, under_reference):
    if isinstance(value, str):
        return mapping.get(value, value) if under_reference else value
    if isinstance(value, list):
        return [rename_references(item, mapping, under_reference) for item in value]
    if isinstance(value, dict):
        return {key: rename_references(item, mapping, key in REFERENCE_KEYS) for key, item in value.items()}
    return value


def copy_example(components, suffix):
    mapping = {component["id"]: f"{component['id']}_{suffix}" for component in components}
    renamed = []
    for component in components:
        clone = rename_references(copy.deepcopy(component), mapping, False)
        clone["id"] = mapping[component["id"]]
        renamed.append(clone)
    return renamed, mapping.get("root")


def message_line(kind, body):
    return json.dumps({"version": "1.0", kind: body}, separators=(",", ":"), ensure_ascii=False)


def components_message(examples, target):
    roots = []
    components = []
    copy_index = 0
    while True:
        name, example_components, _ = examples[copy_index % len(examples)]
        renamed, root = copy_example(example_components, copy_index)
        candidate_roots = roots + ([root] if root else [])
        candidate = [{"id": "root", "component": "Column", "children": candidate_roots}] + components + renamed
        line = message_line("updateComponents", {"surfaceId": SURFACE_ID, "components": candidate})
        if len(line.encode()) > target and components:
            break
        roots, components = candidate_roots, components + renamed
        copy_index += 1
        if len(line.encode()) > target:
            break
    body = {"surfaceId": SURFACE_ID, "components": [{"id": "root", "component": "Column", "children": roots}] + components}
    return message_line("updateComponents", body)


def data_message(examples, target):
    value = {}
    copy_index = 0
    while True:
        name, _, data = examples[copy_index % len(examples)]
        candidate = dict(value)
        candidate[f"{name.replace('-', '_')}_{copy_index}"] = data
        line = message_line("updateDataModel", {"surfaceId": SURFACE_ID, "path": "/", "value": candidate})
        if len(line.encode()) > target and value:
            break
        value = candidate
        copy_index += 1
        if len(line.encode()) > target:
            break
    return message_line("updateDataModel", {"surfaceId": SURFACE_ID, "path": "/", "value": value})


def main():
    examples_dir, output_dir = sys.argv[1], pathlib.Path(sys.argv[2])
    output_dir.mkdir(parents=True, exist_ok=True)
    examples = [example for example in load_examples(examples_dir) if example[2] or example[1]]
    create = message_line("createSurface", {"surfaceId": SURFACE_ID, "catalogId": "https://a2ui.org/catalogs/basic/v1/catalog.json"})
    for label, target in TARGETS.items():
        components = components_message(examples, target)
        data = data_message([example for example in examples if example[2]], target)
        (output_dir / f"components_{label}.jsonl").write_text(create + "\n" + components + "\n")
        (output_dir / f"data_{label}.jsonl").write_text(create + "\n" + data + "\n")
        print(f"{label}: components {len(components.encode())} B, data {len(data.encode())} B")
    gallery = []
    for index, (name, components, data) in enumerate(examples):
        surface = f"gallery_{index}"
        gallery.append(message_line("createSurface", {"surfaceId": surface, "catalogId": "https://a2ui.org/catalogs/basic/v1/catalog.json", "dataModel": data}))
        gallery.append(message_line("updateComponents", {"surfaceId": surface, "components": components}))
        if index >= 2:
            gallery.append(message_line("deleteSurface", {"surfaceId": f"gallery_{index - 2}"}))
    (output_dir / "gallery.jsonl").write_text("\n".join(gallery) + "\n")
    print(f"gallery: {sum(len(line.encode()) + 1 for line in gallery)} B, {len(gallery)} messages")


if __name__ == "__main__":
    main()
