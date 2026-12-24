export const layoutVersion = 0;
export const layoutHash = 0x9ea14330ebb8362bn;
export const headerBytes = 16;
export const alignment = 8;
export const enum_role = { protocol: 1, render: 2, platform: 3, server: 4 };
export const enum_pointer = { down: 1, up: 2, move: 3, cancel: 4, scroll: 5 };
export const enum_key = { down: 1, up: 2, named_base: 1114112 };
export const enum_button = { touch: 256 };
export const enum_modifier = { shift: 1, control: 2, alt: 4, meta: 8 };
export const enum_text = { commit: 1, preedit: 2, delete_surrounding: 3, selection: 4, compose_region: 5 };
export const enum_scheme = { light: 0, dark: 1 };
export const enum_contrast = { normal: 0, high: 1 };
export const enum_motion = { full: 0, reduced: 1 };
export const enum_scroll = { android: 0, ios: 1, desktop: 2 };
export const enum_device = { other: 0, phone: 1, window: 2, browser: 4 };
export const enum_a11y = { focus: 1, activate: 2, set_value: 3, increment: 4, decrement: 5, dismiss: 6, scroll_forward: 7, scroll_backward: 8, long_press: 9 };
export const enum_agent = { activated: 1 };
export const enum_log = { clear: 1 };
export const kind = { hello: 1, commit: 2, pointer: 13, key: 14, text: 15, viewport: 16, frame: 17, preferences: 18, a11y_action: 19, route: 24, open_url: 26 };
export const sizes = { hello: 32, pointer: 56, key: 40, text: 48, viewport: 40, frame: 40, preferences: 48, a11y_action: 40, route: 32, open_url: 24 };
export const fields = {
  hello: [[16, 'u64'], [24, 'u32'], [28, 'u32']],
  pointer: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'i32'], [36, 'i32'], [40, 'i32'], [44, 'i32'], [48, 'u32'], [52, 'u32']],
  key: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32']],
  text: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32'], [40, 'span']],
  viewport: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32']],
  frame: [[16, 'u64'], [24, 'u64'], [32, 'u32'], [36, 'u32']],
  preferences: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32'], [40, 'u32']],
  a11y_action: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32']],
  route: [[16, 'u64'], [24, 'span']],
  open_url: [[16, 'span']],
};
