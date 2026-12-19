export const layoutVersion = 0;
export const layoutHash = 0xd8daa53a0a0d4422n;
export const headerBytes = 16;
export const alignment = 8;
export const enum_role = { protocol: 1, render: 2, platform: 3, server: 4 };
export const enum_value = { null: 0, boolean: 1, number: 2, string: 3, object: 4, array: 5, program: 6 };
export const enum_surface = { send_data_model: 1 };
export const enum_property = { action: 1, event: 2 };
export const enum_pointer = { down: 1, up: 2, move: 3, cancel: 4, scroll: 5 };
export const enum_key = { down: 1, up: 2, named_base: 1114112 };
export const enum_modifier = { shift: 1, control: 2, alt: 4, meta: 8 };
export const enum_text = { commit: 1, preedit: 2, delete_surrounding: 3, selection: 4, compose_region: 5 };
export const enum_scheme = { light: 0, dark: 1 };
export const enum_contrast = { normal: 0, high: 1 };
export const enum_motion = { full: 0, reduced: 1 };
export const enum_scroll = { android: 0, ios: 1 };
export const enum_a11y = { focus: 1, activate: 2, set_value: 3, increment: 4, decrement: 5, dismiss: 6, scroll_forward: 7, scroll_backward: 8, long_press: 9 };
export const enum_named = { enter: 0, backspace: 1, delete: 2, tab: 3, escape: 4, arrow_left: 5, arrow_right: 6, arrow_up: 7, arrow_down: 8, home: 9, end: 10, page_up: 11, page_down: 12, insert: 13, caps_lock: 14, shift: 15, control: 16, alt: 17, meta: 18, context_menu: 19, f1: 20, f2: 21, f3: 22, f4: 23, f5: 24, f6: 25, f7: 26, f8: 27, f9: 28, f10: 29, f11: 30, f12: 31 };
export const enum_accessibility = { label: 248, description: 249, live: 250, hidden: 251 };
export const enum_live = { off: 0, polite: 1, assertive: 2 };
export const kind = { hello: 1, pointer: 13, key: 14, text: 15, viewport: 16, frame: 17, preferences: 18, a11y_action: 19 };
export const sizes = { hello: 32, pointer: 56, key: 40, text: 48, viewport: 40, frame: 40, preferences: 48, a11y_action: 40 };
export const fields = {
  hello: [[16, 'u64'], [24, 'u32'], [28, 'u32']],
  pointer: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'i32'], [36, 'i32'], [40, 'i32'], [44, 'i32'], [48, 'u32'], [52, 'u32']],
  key: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32']],
  text: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32'], [40, 'span']],
  viewport: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32']],
  frame: [[16, 'u64'], [24, 'u64'], [32, 'u32'], [36, 'u32']],
  preferences: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32'], [40, 'u32']],
  a11y_action: [[16, 'u64'], [24, 'u32'], [28, 'u32'], [32, 'u32'], [36, 'u32']],
};
