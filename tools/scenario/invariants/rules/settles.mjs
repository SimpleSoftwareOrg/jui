// 4 s (of record time) after the last input, `jui_engine_animating` is false: long-press timers, springs and glides end (an iOS momentum
// glide takes about 2.6 s)
export default (detail) => `still animating ${detail} s after the last input`;
