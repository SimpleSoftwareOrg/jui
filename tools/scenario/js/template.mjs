// formatString's text as the protocol reads it (protocol/src/template.c): text, \${ for a literal opener, and ${...} with a path, a literal or a
// call with named arguments, any of them nested in another ${}. template_test.mjs holds the two to the same programs for every scenario.
import { NONE } from './records.mjs';

const space = /[ \t\n\r]*/y;
const number = /[-+]?(?=\.?\d)[\d.]*(?:[eE][-+]?\d*)?/y;
const keyword = /(true|false|null)(?!\p{XID_Continue})/uy;
const token = /@[A-Za-z_]\w*|(?:\p{XID_Continue}|[/.-])*/uy;
const argument = /\p{XID_Start}\p{XID_Continue}*/uy;
const escapes = { n: '\n', t: '\t', r: '\r' };

// Writes `text` with `writer` (a ProgramWriter) as a string, or as its parts and a concat.
export function writeTemplate(writer, text) {
  if (!text.includes('${')) {
    writer.text('string', text);
    return;
  }
  let at = 0;
  let parts = 0;
  const first = writer.ops.length;
  const read = (pattern) => {
    pattern.lastIndex = at;
    const found = pattern.exec(text)?.[0];
    at += found?.length ?? 0;
    return found;
  };
  const take = (mark) => {
    read(space);
    if (!text.startsWith(mark, at)) return false;
    at += mark.length;
    return true;
  };
  const fail = (why) => {
    throw new Error(`formatString "${text}": ${why} at ${at}`);
  };

  const call = (name) => {
    let count = 0;
    while (!take(')')) {
      const key = read(argument) ?? fail('an argument name is missing');
      if (!take(':')) fail("':' is missing after an argument name");
      if (name !== '@index') writer.text('string', key);
      else if (key !== 'offset') fail('@index only takes an offset');
      value();
      take(',');
      count += 1;
    }
    if (name === '@index') {
      if (count === 0) writer.number(0);
      writer.emit('index');
      return;
    }
    writer.emit('object', count);
    writer.text('call', name, 0, NONE);
  };

  const value = () => {
    read(space);
    if (take('${')) {
      if (take('}')) {
        writer.text('string', '');
        return;
      }
      value();
      if (!take('}')) fail("'}' is missing");
      return;
    }
    const quote = text[at];
    if (quote === "'" || quote === '"') {
      let written = '';
      for (at += 1; at < text.length && text[at] !== quote; at += 1) {
        if (text[at] !== '\\') written += text[at];
        else {
          at += 1;
          written += escapes[text[at]] ?? text[at] ?? '\\';
        }
      }
      at += 1;
      writer.text('string', written);
      return;
    }
    const digits = read(number);
    if (digits !== undefined) {
      writer.number(Number(digits));
      return;
    }
    const word = read(keyword);
    if (word !== undefined) {
      writer.emit(word);
      return;
    }
    const name = read(token) ?? '';
    if (take('(')) call(name);
    else if (name === '' || name.startsWith('@')) fail('unexpected characters in an expression');
    else writer.text('path', name);
  };

  while (at < text.length) {
    if (text.startsWith('\\${', at)) {
      writer.text('string', '${');
      at += 3;
    } else if (text.startsWith('${', at)) {
      at += 2;
      if (take('}')) continue;
      value();
      if (!take('}')) fail("'}' is missing");
    } else {
      let end = at;
      while (end < text.length && !text.startsWith('${', end) && !text.startsWith('\\${', end)) end += 1;
      writer.text('string', text.slice(at, end));
      at = end;
    }
    parts += 1;
  }
  if (parts === 0) writer.text('string', '');
  const plain = parts === 1 && writer.ops.length === first + 1 && writer.ops[first].code === writer.table.ops.string;
  if (!plain && parts > 0) writer.emit('concat', parts);
}
