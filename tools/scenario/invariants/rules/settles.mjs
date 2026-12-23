// 4 s (of record time) after the last input, `jui_engine_animating` is false: long-press timers, springs and glides end (an iOS momentum
// glide takes about 2.6 s)
// It lets a running clock be: on a copy of the engine it plays up to 60 of the pending wake-ups, and each may change one component's text and value
// only; a wake-up that changes anything else, the place of a neighbour included, fails.
export default (detail) => `still animating ${detail} s after the last input`;
