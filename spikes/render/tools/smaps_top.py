import sys

KEYS = ("Rss:", "Pss:", "Anonymous:")


def mappings(pid):
    totals = {}
    name = None
    for line in open(f"/proc/{pid}/smaps"):
        fields = line.split()
        if "-" in fields[0] and len(fields) >= 5:
            name = fields[5] if len(fields) > 5 else "[anonymous]"
            totals.setdefault(name, {key: 0 for key in KEYS})
        elif fields[0] in KEYS:
            totals[name][fields[0]] += int(fields[1])
    return totals


def short(name):
    return name.rsplit("/", 1)[-1]


def main():
    totals = mappings(sys.argv[1])
    ordered = sorted(totals.items(), key=lambda item: -item[1]["Rss:"])
    print("| mapping | RSS KiB | PSS KiB | anonymous KiB |")
    print("|---|---|---|---|")
    for name, values in ordered[: int(sys.argv[2]) if len(sys.argv) > 2 else 10]:
        print(f"| {short(name)} | {values['Rss:']} | {values['Pss:']} | {values['Anonymous:']} |")
    rss = sum(values["Rss:"] for values in totals.values())
    pss = sum(values["Pss:"] for values in totals.values())
    print(f"| **all** | {rss} | {pss} | {sum(values['Anonymous:'] for values in totals.values())} |")


main()
