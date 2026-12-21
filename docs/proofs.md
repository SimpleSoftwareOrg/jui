# Bounded proofs (#78)

`tools/proofs/` holds CBMC harnesses. In each one the input bytes are fully nondeterministic up to a stated capacity. CBMC proves that
for every such input:

- no array or pointer access leaves its object, with no null or dangling dereference;
- no signed or unsigned arithmetic overflows, no conversion loses a value, and no shift or division is undefined;
- every claim the harness states holds;
- no loop needs more unwinding than its bound (`--unwinding-assertions`), so nothing past the bound is left unchecked.

The proofs run only the product's own sources, compiled by CBMC from the checkout. Static buffers count as objects of their declared
size, so "static buffers respected" is the bounds check.

| Proof | Code | Input | Claims beyond memory and arithmetic safety |
|---|---|---|---|
| `records_check` | `records/src/records.c` `records_check`, `records_child` (the gate every record passes before the core folds it) | up to 64 bytes | an accepted record fits the bytes given and has a known kind; every span of an accepted record lies inside it; a child of a `children` record is a component slot |
| `records_program` | `records/src/program.c` `records_program_check`, `records_program_op` (property programs the fold stores) | up to 76 bytes (a header, three ops, a number) | every op of an accepted program reads back, is known, and its text, number or function operand lies inside the program |
| `path_next` | `core/data/src/path.c` `path_next` (binding paths split into segments) | up to 8 bytes | each segment is non-empty, inside the path, with no slash at either end; the walk moves forward and ends at the end of the path |
| `path_segment` | `core/data/src/path.c` `path_decode`, `path_is_key`, `path_index_below`, `path_forbidden` (one segment resolved against a key or an index) | segment and key up to 6 bytes each, any index limit below `jui_data_length_cap` | decoding stays inside its buffer; a matched key is never longer than its segment; an index is at most its limit and starts with a digit |

`tools/proofs/proofs.tsv` lists each proof with its time budget, its unwind bounds and its sources. `tools/proofs/run.sh` runs them in
parallel. The CI job `proofs` runs every row on each PR and fails when a proof fails or runs over its budget. All four take about 20 s
together.

## CBMC, hermetically

The CI images (ubuntu-24.04) have no CBMC. `tools/proofs/cbmc.sh` fetches the upstream release package `ubuntu-24.04-cbmc-6.11.0-Linux.deb`
from diffblue/cbmc, checks it against its sha256 pin, and unpacks it with `dpkg-deb -x`. It needs no root and installs nothing. It is
pinned the way the gate pins Buck2 and LLVM. When the gate gains a `fetched_tree` for CBMC in its `toolchains/`, the script can go.

## Not proved yet

- **The data tree** (`jui_data_find`, `jui_data_set`, `jui_data_pointer` on a live `JuiData`): the harnesses are
  `tools/proofs/data_find_proof.c` (any path, also relative to a scope it found) and `data_write_proof.c` (set and put any value at any
  path, then close). They are not in `proofs.tsv`, because CBMC 6.11 does not finish them. `jui_data_init` writes 2,048 node slots and
  4,096 handles, and every later read of a node goes through that chain of writes. After 300 s symbolic execution has not finished, and
  CBMC crashed after 15 min. Two ways forward: make the data caps a build-time choice so a proof can build a 16-node `JuiData` (core
  lane), or prove `tree_step` and `jui_data_find` modularly with CBMC function contracts over any well-formed tree.
- **The engine fold** (`jui_engine_apply` on one record): `JuiEngine` is about 390 KB of static pools, so it hits the same wall, harder.
  The record gate (`records_check`) and the program gate (`records_program_check`) it relies on are proved above.
- **Layout and hit test** (plan §5, milestone 0.8): next, after the data tree. They need the same small-cap build.
