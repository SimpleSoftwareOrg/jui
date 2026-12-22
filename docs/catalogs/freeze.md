# Freezing the v1 catalogs (draft for #82)

*Draft, nothing is frozen yet · ticket #82, milestone 1.0 · owner of the decision: the lead (and the owner for the open questions)*

JUI ships eight catalogs of its own, each with the id `io.github.simplesoftwareorg.jui.<name>.v1`:

| catalog | components | catalog | components |
|---|---:|---|---:|
| nav | 7 | display | 5 |
| overlay | 8 | pos | 4 |
| table | 6 | chart | 7 |
| form | 8 | edit | 1 |

Basic is not on the list: its id belongs to the A2UI specification (`https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json`)
and changes only with the spec.

## What a frozen v1 id promises an agent

An agent that wrote against `…<name>.v1` keeps working, byte for byte, in every later JUI release that advertises that id.

1. **The schema file is fixed.** `catalogs/<name>/catalog.json` no longer changes, not even a description: the catalog hash is the
   SHA-256 of the file's bytes ([packages.md](../packages.md)), the protocol sends it in the `catalog` record and the core binds a
   package only to the hash it was built for. A changed byte is a new catalog.
2. **Component names and their order.** A component's type index is its place in `components`; the records carry the index, so no
   component is added, removed or moved.
3. **Properties, their slots and their enumerations.** A property's slot is its place in `properties` (`weight` stays slot 7), and an
   enumeration value is sent as its index plus one. Names, order, types, `required` and `default` stay.
4. **Behaviour as written.** The per-catalog page in this directory (nav.md, table.md, …) is the contract for what each property does
   and which actions are sent with which context. A fix that makes a package match its page is allowed; a change of the page is not.

## What stays free after the freeze

- Package code, looks, theme tokens, goldens, sizes and the window table: an agent cannot see them.
- New catalogs (a new name, `….v1`), and new JUI extensions that sit outside the frozen files.
- Bug fixes and accessibility that do not change a property's meaning (for example per-row a11y, a wider number read in the core).

## Changing a frozen catalog: v2

- A change goes into `catalogs/<name>/v2/catalog.json` with the id `…<name>.v2` and its own hash; the v1 file stays.
- A release may advertise both ids in `supportedCatalogIds`; the package keeps one descriptor per id (one type table each) or a v1
  adapter that maps v1 slots onto v2 ones. Whether both ship by default, and for how long, is a lead decision per catalog.
- The scenarios of a v1 catalog keep running against v1 for as long as v1 is advertised.

## The compatibility test (the issue's exit criterion)

- `catalogs/frozen.tsv`: one row per frozen id: name, id, hash, component count.
- A test next to `tools/packages/tests/` that, for every row, recomputes `catalog.sh hash` and fails on any difference, and compares
  `catalog.sh json` (names, slots, enumerations) with a stored copy so a failure says which component or property moved.
- The protocol's generated tables and the scenario compiler already read the same model, so the test covers both paths.

## Before freezing: known schema work

- More property slots per component (core #453, slots 8–15). Calendar `min`, `max` and `firstDayOfWeek` use them (DateRangePicker
  has `firstDayOfWeek` too), and so does DataGrid `selectAllLabel` (#757); any other property a catalog still lacks. After the
  freeze these need v2, so they should land first.
- Calendar `view: week` promises hour bands for reservations; the schema has no reservation data yet. Either add it or narrow the
  description to the week strip JUI draws today.
- MoneyInput amounts are read as 32-bit integers (21,474,836.47 in a two-digit currency). The schema says integer minor units with no
  bound; decide whether that bound is part of v1 (a documented limit) or the core reads wider numbers.
- Descriptions: one pass over every `description` for spelling and for promises the packages do not keep, because after the freeze
  even a typo fix changes the hash.
- Enumerations: check that every enum lists all values a v1 agent may want (adding one later is a v2 change).

## Open questions

1. Freeze all eight catalogs at once at 1.0, or each when its milestone is done (nav and overlay are the most settled)?
2. Is an appended component or property (new index at the end, old indices unchanged) a v1 change or v2? Strict v2 keeps the hash
   rule simple; append-only would need the core to bind on a hash set rather than one hash.
3. How long a v1 id stays advertised after its v2 ships.
