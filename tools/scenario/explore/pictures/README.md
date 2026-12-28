# `tools/scenario/explore/pictures`

Watches an exploration through the `onStep` hook of `tools/scenario/explore/explore.mjs` (#1635), collects frames whose painted list of things to draw is equal (`trace: "paint"` when enabled, otherwise `viewport`, `preferences`, `digest` and `draws`) but that were reached in different ways, and compares their pictures from the software renderer.

Ways that share a prefix are rendered together in one runner invocation to reduce replay cost. For one frame in 50, it also draws the same content in a fresh runner (without the history) and compares the two pictures.

## Equality rule

Two pictures of the same size are equal when no channel differs by more than 1 and at most 1 in 1,000 pixels differs at all.

The limit becomes 0 when #2098 is solved (what is left of #468).

Pictures of different sizes are skipped.

## Processor time budget

Cost is held near 10% of the processor time of the exploration (`process.cpuUsage()` plus waited-for runner CPU time from `/proc/self/stat`, not wall time): one pair and one fresh frame are always compared (the first fresh frame runs right after the first pair), then further pairs and fresh frames while the share allows, so a short exploration may cost more.

The last line reports the number of pairs compared, pairs left out, findings, fresh checks, skipped checks, and the CPU share. When no pair is compared, the tool exits non-zero.

## Findings and storage (R5)

Pictures live in memory; only a find is written. Each picture is released after its last pair is compared, so at most two raw pictures stay in memory at once. Peak RSS measured on `till`: 141.9 MB for 2,000 steps (114.4 MB for 200 steps, 126.8 MB for 500 steps).

A difference is saved as `picture_depends_on_history-<N>/` containing:

- `way-a.jsonl` and `way-b.jsonl`, each marking the checks drawn in that run with `expect.golden` so both files can be replayed with the same history
- `picture-a.png` and `picture-b.png`
- `diff.png`
- `finding.json` (which records `kind`: `two_ways` or `fresh_runner`)

## Usage

```sh
RUNNER=<runner binary> node tools/scenario/explore/pictures/pictures.mjs --start till --steps 200 --out scenarios/found
```
