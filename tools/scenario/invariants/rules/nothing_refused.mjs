// the frame took everything its components drew: a text, draw, target, clip or a11y entry past a cap of the profile is left out without a
// sign (`frame.refused`). A LogView in a high window lost rows that way, because all text of a frame shares 8 KiB (#950)
// A check of such a frame fails too, unless its `expect` line has `notShown` (docs/scenarios.md, Expectations). Found between checks and in every
// variant; a scenario that means to lose something lists the rule as `known`.
export default (detail) => `the frame refused ${detail} of what its components drew: a cap of the profile is full, and the rest is missing on screen`;
