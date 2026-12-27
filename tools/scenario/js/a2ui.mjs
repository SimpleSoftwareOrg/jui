import { NONE, NO_CATALOG, ProgramWriter } from './records.mjs';
import { locationKind, nestedReferences, nestedUnder } from './basic.mjs';
import { writeTemplate } from './template.mjs';

const reserved = new Set(['id', 'component', '@catalogId']);
const childKeys = new Set(['children', 'child']);
// The older spellings that the protocol still takes (protocol/src/legacy.c), unless the component's catalog declares the bare name.
const legacyKeys = new Set(['catalogId', 'metadata', 'accessibility', 'checks']);

function declares(type, key) {
  return type?.members?.includes(key) || type?.slots?.has(key) || false;
}
const listKinds = new Set(['child_list', 'component_list']);

function memberOf(type, key) {
  const index = type?.members ? type.members.indexOf(key) : -1;
  return index >= 0 ? index : NONE;
}

export function takesChildren(type, key, value) {
  const kind = type?.locations ? locationKind(type, key) : childKeys.has(key) ? 'named' : 'any';
  const single = typeof value === 'string';
  const many = Array.isArray(value) || (value !== null && typeof value === 'object' && typeof value.componentId === 'string');
  return (kind === 'component_id' && single) || (listKinds.has(kind) && many) || (kind === 'named' && (single || many));
}

function checkSchema(type, definition) {
  for (const property of type?.schema ?? []) {
    const value = definition[property.name];
    if (property.required && value === undefined) {
      throw new Error(`${definition.component} ${definition.id}: missing required property ${property.name}`);
    }
    if (typeof value === 'string' && property.values.length > 0 && !property.values.includes(value)) {
      throw new Error(`${definition.component} ${definition.id}: ${property.name} "${value}" is not in the catalog`);
    }
  }
}

export class Interner {
  constructor(table) {
    this.table = table;
    this.surfaces = new Map();
    this.catalogs = new Map();
    this.components = new Map();
    this.componentIds = [];
    this.surfaceIds = [];
    this.nextComponent = 0;
  }

  surface(surfaceId) {
    if (!this.surfaces.has(surfaceId)) {
      const free = this.surfaceIds.findIndex((entry) => entry === undefined);
      const slot = free >= 0 ? free : this.surfaceIds.length;
      this.surfaces.set(surfaceId, slot);
      this.surfaceIds[slot] = surfaceId;
    }
    return this.surfaces.get(surfaceId);
  }

  dropSurface(surfaceId) {
    const slot = this.surfaces.get(surfaceId);
    this.surfaces.delete(surfaceId);
    if (slot !== undefined) this.surfaceIds[slot] = undefined;
  }

  component(surfaceId, componentId) {
    const key = `${surfaceId}\u0000${componentId}`;
    if (!this.components.has(key)) {
      this.components.set(key, this.nextComponent);
      this.componentIds[this.nextComponent] = { surfaceId, componentId };
      this.nextComponent += 1;
    }
    return this.components.get(key);
  }

  catalog(catalogId) {
    return this.catalogs.get(catalogId);
  }

  addCatalog(catalogId) {
    const slot = this.catalogs.size;
    this.catalogs.set(catalogId, slot);
    return slot;
  }

  names() {
    return { surfaces: this.surfaceIds, components: this.componentIds };
  }
}

export class Compiler {
  constructor(table, interner, emit) {
    this.table = table;
    this.ids = interner;
    this.emit = emit;
    this.surfaceCatalog = new Map();
    this.messages = 0;
  }

  message(message) {
    if (message.createSurface) this.createSurface(message.createSurface);
    else if (message.updateComponents) this.updateComponents(message.updateComponents);
    else if (message.updateDataModel) this.updateDataModel(message.updateDataModel);
    else if (message.deleteSurface) this.deleteSurface(message.deleteSurface);
    else if (message.juiAppendLog) this.appendLog(message.juiAppendLog);
    else if (message.juiAnswered) this.answered(message.juiAnswered);
    else throw new Error(`unsupported message: ${Object.keys(message).join(',')}`);
    this.messages += 1;
    this.emit('commit', { message: this.messages, flags: 0 });
  }

  catalogSlot(catalogId) {
    let slot = this.ids.catalog(catalogId);
    if (slot === undefined) {
      slot = this.ids.addCatalog(catalogId);
      const model = this.models().get(catalogId);
      this.emit('catalog', { catalog: slot, type_count: model ? model.types.size : 0, catalog_hash: model ? model.hash : 0, catalog_id: catalogId,
        size_hints: model?.hints ?? new Uint8Array(0) });
    }
    return slot;
  }

  createSurface(body) {
    const catalog = this.catalogSlot(body.catalogId);
    const surface = this.ids.surface(body.surfaceId);
    this.surfaceCatalog.set(body.surfaceId, catalog);
    const flags = body.sendDataModel ? this.table.enums.surface_send_data_model : 0;
    this.emit('surface_create', { surface, catalog, flags, surface_id: body.surfaceId, catalog_id: body.catalogId });
    if (body.components) this.updateComponents({ surfaceId: body.surfaceId, components: body.components });
    if (body.dataModel) this.updateDataModel({ surfaceId: body.surfaceId, path: '', value: body.dataModel });
  }

  deleteSurface(body) {
    this.emit('surface_delete', { surface: this.ids.surface(body.surfaceId) });
    this.ids.dropSurface(body.surfaceId);
  }

  appendLog(body) {
    const encoder = new TextEncoder();
    const lines = body.lines.flatMap((line) => [...encoder.encode(line), 0]);
    this.emit('log_append', {
      surface: this.ids.surface(body.surfaceId), component: this.ids.component(body.surfaceId, body.componentId), count: body.lines.length,
      flags: body.clear ? this.table.enums.log_clear : 0, dropped: 0, lines: new Uint8Array(lines),
    });
  }

  // Every session of a scenario is the one that is answered.
  answered(body) {
    const input = /^[0-9a-f]{16}-(0|[1-9][0-9]{0,9})$/.exec(body.press);
    if (!input) throw new Error(`juiAnswered: no number of a press: ${body.press}`);
    this.emit('answered', { input: Number(input[1]) });
  }

  updateComponents(body) {
    const surface = this.ids.surface(body.surfaceId);
    for (const component of body.components) this.component(body.surfaceId, surface, component);
  }

  // `definition` with every legacy spelling renamed, in the order written.
  renamed(surfaceId, written) {
    const catalogId = written['@catalogId'] ?? written.catalogId;
    const catalog = catalogId ? this.catalogSlot(catalogId) : this.surfaceCatalog.get(surfaceId);
    const type = this.typeOf(catalog, written.component);
    const entries = Object.entries(written).map(([key, value]) => [legacyKeys.has(key) && !declares(type, key) ? `@${key}` : key, value]);
    const definition = Object.fromEntries(entries);
    if (Object.keys(definition).length !== entries.length) throw new Error(`${written.component} ${written.id}: a key and its legacy spelling`);
    return definition;
  }

  component(surfaceId, surface, written) {
    const definition = this.renamed(surfaceId, written);
    const slot = this.ids.component(surfaceId, definition.id);
    const keys = Object.keys(definition).filter((key) => !reserved.has(key));
    const catalogId = definition['@catalogId'];
    const catalog = catalogId ? this.catalogSlot(catalogId) : this.surfaceCatalog.get(surfaceId);
    const type = this.typeOf(catalog, definition.component);
    checkSchema(type, definition);
    const edges = keys.filter((key) => takesChildren(type, key, definition[key]));
    this.emit('component', {
      surface, component: slot, catalog, type: type ? type.kind : NONE, property_count: keys.length - edges.length, flags: 0,
      component_id: definition.id, type_name: definition.component,
    });
    for (const key of keys) {
      const member = memberOf(type, key);
      if (edges.includes(key)) {
        this.children(surfaceId, surface, slot, { key: member, key_name: key }, definition[key]);
        continue;
      }
      this.property(surface, slot, key, this.slotValue(type, key, definition[key]));
      if (type?.locations && nestedUnder(type, key)) {
        for (const found of nestedReferences(type, key, definition[key])) {
          this.children(surfaceId, surface, slot, { key: member, key_name: found.pointer }, found.id);
        }
      }
    }
  }

  models() {
    return this.table.catalogs ?? new Map();
  }

  typeOf(catalog, name) {
    const catalogId = [...this.ids.catalogs].find(([, slot]) => slot === catalog)?.[0];
    return this.models().get(catalogId)?.types.get(name);
  }

  slotValue(type, key, value) {
    if (type?.members) return { key: memberOf(type, key), value };
    const property = type?.slots.get(key);
    const index = property && typeof value === 'string' ? property.values.indexOf(value) : -1;
    return { key: property ? property.slot : NONE, value: index >= 0 ? index + 1 : value };
  }

  children(surfaceId, surface, slot, location, value) {
    const base = { surface, component: slot, flags: 0, ...location };
    if (typeof value === 'string' || Array.isArray(value)) {
      const list = (typeof value === 'string' ? [value] : value).map((id) => this.ids.component(surfaceId, id));
      const words = new Uint8Array(new Uint32Array(list).buffer);
      this.emit('children', { ...base, template: NONE, count: list.length, list: words });
      return;
    }
    const template = this.ids.component(surfaceId, value.componentId);
    this.emit('children', { ...base, template, count: 0, path: value.path });
  }

  property(surface, slot, key, keyed) {
    const { value } = keyed;
    const base = { surface, component: slot, key: keyed.key, flags: 0, key_name: key };
    const values = this.table.enums;
    if (key === 'action') {
      const flags = values.property_action | (value.functionCall ? 0 : values.property_event);
      this.emit('property', { ...base, value: values.value_program, flags, text: this.program(actionValue(value)) });
    } else if (typeof value === 'string') {
      this.emit('property', { ...base, value: values.value_string, text: value });
    } else if (typeof value === 'number') {
      this.emit('property', { ...base, value: values.value_number, number: value });
    } else if (typeof value === 'boolean') {
      this.emit('property', { ...base, value: values.value_boolean, number: value ? 1 : 0 });
    } else if (value === null) {
      this.emit('property', { ...base, value: values.value_null });
    } else {
      this.emit('property', { ...base, value: values.value_program, text: this.program(wrappedEvent(key, value) ? actionValue(value) : value) });
    }
  }

  program(value) {
    const writer = new ProgramWriter(this.table);
    this.value(writer, value);
    return writer.finish();
  }

  value(writer, value) {
    if (value === null) writer.emit('null');
    else if (typeof value === 'boolean') writer.emit(value ? 'true' : 'false');
    else if (typeof value === 'number') writer.number(value);
    else if (typeof value === 'string') writer.text('string', value);
    else if (Array.isArray(value)) this.list(writer, value);
    else if ('@path' in value) writer.text('path', value['@path']);
    else if ('@call' in value) this.call(writer, value);
    else this.object(writer, value);
  }

  list(writer, items) {
    for (const item of items) this.value(writer, item);
    writer.emit('list', items.length);
  }

  object(writer, object) {
    const entries = Object.entries(object);
    for (const [key, item] of entries) {
      writer.text('string', key);
      this.value(writer, item);
    }
    writer.emit('object', entries.length);
  }

  call(writer, call) {
    if (call['@call'] === '@index') {
      this.value(writer, call.args?.offset ?? 0);
      writer.emit('index');
      return;
    }
    const args = call.args ?? {};
    if (call['@call'] === 'formatString' && typeof args.value === 'string') this.formatArgs(writer, args);
    else this.object(writer, args);
    const catalog = call.catalogId ? this.ids.catalog(call.catalogId) ?? NO_CATALOG : 0;
    writer.text('call', call['@call'], catalog, NONE);
  }

  formatArgs(writer, args) {
    const entries = Object.entries(args);
    for (const [key, item] of entries) {
      writer.text('string', key);
      if (key === 'value') writeTemplate(writer, item);
      else this.value(writer, item);
    }
    writer.emit('object', entries.length);
  }

  updateDataModel(body) {
    const surface = this.ids.surface(body.surfaceId);
    const path = body.path === undefined || body.path === '/' ? '' : body.path;
    if (body.value === null) {
      this.emit('data_delete', { surface, flags: 0, path });
      return;
    }
    const pending = body.juiWindow ? this.windowWrites(surface, path, body) : [[path, body.value]];
    while (pending.length > 0) {
      const [at, value] = pending.shift();
      this.emit('data_write', { surface, flags: 0, ...this.dataValue(value), path: at });
      if (value !== null && typeof value === 'object') {
        for (const [key, item] of Object.entries(value)) pending.push([`${at}/${escapePointer(key)}`, item]);
      }
    }
  }

  windowWrites(surface, path, body) {
    const { offset = 0, length } = body.juiWindow;
    this.emit('data_write', { surface, flags: 0, value: this.table.enums.value_array, number: length, path });
    return (body.value ?? []).map((item, index) => [`${path}/${offset + index}`, item]);
  }

  dataValue(value) {
    const values = this.table.enums;
    if (value === null) return { value: values.value_null };
    if (typeof value === 'boolean') return { value: values.value_boolean, number: value ? 1 : 0 };
    if (typeof value === 'number') return { value: values.value_number, number: value };
    if (typeof value === 'string') return { value: values.value_string, text: value };
    return { value: Array.isArray(value) ? values.value_array : values.value_object };
  }
}

// a second action of a component, such as `queryAction`: `{"event": {...}}` and nothing beside it is written as the event, as the protocol does
function wrappedEvent(key, value) {
  const { event } = value;
  return key !== 'action' && key.endsWith('Action') && Object.keys(value).length === 1 && event !== null && typeof event === 'object' && !Array.isArray(event);
}

function actionValue(action) {
  if (action.functionCall) return { functionCall: action.functionCall };
  const event = action.event ?? {};
  const value = { name: event.name };
  if (event.context !== undefined) value.context = event.context;
  if (event.userMessage !== undefined) value.userMessage = event.userMessage;
  return value;
}

function escapePointer(key) {
  return String(key).replaceAll('~', '~0').replaceAll('/', '~1');
}
