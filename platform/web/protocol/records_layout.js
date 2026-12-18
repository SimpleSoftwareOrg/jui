export const layoutVersion = 0;
export const layoutHash = 0x2471fc9087b2ebe8n;
export const headerBytes = 16;
export const alignment = 8;
export const none = 0xffffffff;
export const caps = { surface: 16, catalog: 8, component: 4096, type: 256, key: 256, function: 256, pointer: 16, record_bytes: 65536, program_ops: 256, program_stack: 32, field: 8 };
export const enum_role = { protocol: 1, render: 2, platform: 3, server: 4 };
export const enum_value = { null: 0, boolean: 1, number: 2, string: 3, object: 4, array: 5, program: 6 };
export const enum_surface = { send_data_model: 1 };
export const enum_property = { action: 1 };
export const enum_pointer = { down: 1, up: 2, move: 3, cancel: 4, scroll: 5 };
export const enum_key = { down: 1, up: 2, named_base: 1114112 };
export const enum_modifier = { shift: 1, control: 2, alt: 4, meta: 8 };
export const enum_text = { commit: 1, preedit: 2 };
export const enum_scheme = { light: 0, dark: 1 };
export const enum_contrast = { normal: 0, high: 1 };
export const enum_motion = { full: 0, reduced: 1 };
export const code = { validation_failed: 1, unallowed_parent: 2, unallowed_child: 3, integrity_error: 4, catalog_not_found: 5, catalog_error: 6, expression_error: 7, execution_error: 8, invalid_function_call: 9, unknown_function: 10, recursion_limit_exceeded: 11, data_error: 12, invalid_action: 13, invalid_reserved_key: 14 };
export const op = { null: 1, true: 2, false: 3, number: 4, string: 5, list: 6, object: 7, path: 8, call: 9, index: 10, component: 11, concat: 12 };
export const kind = { hello: 1, commit: 2, catalog: 3, surface_create: 4, surface_delete: 5, component: 6, property: 7, children: 8, data_write: 9, data_delete: 10, action: 11, error: 12, pointer: 13, key: 14, text: 15, viewport: 16, frame: 17, preferences: 18 };
export const sizes = { hello: 32, commit: 24, catalog: 40, surface_create: 48, surface_delete: 24, component: 56, property: 64, children: 64, data_write: 56, data_delete: 32, action: 48, error: 48, pointer: 56, key: 40, text: 48, viewport: 40, frame: 40, preferences: 40 };
export const fields = {
  hello: { layout_hash: [16, 'u64'], version: [24, 'u32'], role: [28, 'u32'] },
  commit: { message: [16, 'u32'], flags: [20, 'u32'] },
  catalog: { catalog: [16, 'u32'], type_count: [20, 'u32'], catalog_hash: [24, 'u64'], catalog_id: [32, 'span'] },
  surface_create: { surface: [16, 'u32'], catalog: [20, 'u32'], flags: [24, 'u32'], reserved: [28, 'u32'], surface_id: [32, 'span'], catalog_id: [40, 'span'] },
  surface_delete: { surface: [16, 'u32'], reserved: [20, 'u32'] },
  component: { surface: [16, 'u32'], component: [20, 'u32'], catalog: [24, 'u32'], type: [28, 'u32'], property_count: [32, 'u32'], flags: [36, 'u32'], component_id: [40, 'span'], type_name: [48, 'span'] },
  property: { surface: [16, 'u32'], component: [20, 'u32'], key: [24, 'u32'], value: [28, 'u32'], flags: [32, 'u32'], reserved: [36, 'u32'], number: [40, 'f64'], key_name: [48, 'span'], text: [56, 'span'] },
  children: { surface: [16, 'u32'], component: [20, 'u32'], key: [24, 'u32'], template: [28, 'u32'], count: [32, 'u32'], flags: [36, 'u32'], key_name: [40, 'span'], list: [48, 'span'], path: [56, 'span'] },
  data_write: { surface: [16, 'u32'], value: [20, 'u32'], flags: [24, 'u32'], reserved: [28, 'u32'], number: [32, 'f64'], path: [40, 'span'], text: [48, 'span'] },
  data_delete: { surface: [16, 'u32'], flags: [20, 'u32'], path: [24, 'span'] },
  action: { surface: [16, 'u32'], component: [20, 'u32'], input: [24, 'u32'], flags: [28, 'u32'], time: [32, 'u64'], payload: [40, 'span'] },
  error: { code: [16, 'u32'], surface: [20, 'u32'], component: [24, 'u32'], reserved: [28, 'u32'], path: [32, 'span'], message: [40, 'span'] },
  pointer: { time: [16, 'u64'], phase: [24, 'u32'], pointer: [28, 'u32'], pos_x: [32, 'i32'], pos_y: [36, 'i32'], delta_x: [40, 'i32'], delta_y: [44, 'i32'], buttons: [48, 'u32'], modifiers: [52, 'u32'] },
  key: { time: [16, 'u64'], phase: [24, 'u32'], code: [28, 'u32'], modifiers: [32, 'u32'], flags: [36, 'u32'] },
  text: { time: [16, 'u64'], phase: [24, 'u32'], cursor_start: [28, 'u32'], cursor_end: [32, 'u32'], reserved: [36, 'u32'], text: [40, 'span'] },
  viewport: { time: [16, 'u64'], width: [24, 'u32'], height: [28, 'u32'], scale: [32, 'u32'], reserved: [36, 'u32'] },
  frame: { time: [16, 'u64'], wall: [24, 'u64'], frame: [32, 'u32'], reserved: [36, 'u32'] },
  preferences: { time: [16, 'u64'], scheme: [24, 'u32'], contrast: [28, 'u32'], motion: [32, 'u32'], text_scale: [36, 'u32'] },
};
