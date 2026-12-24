// The replay ring (#26) of a page that records: the core's ring as jui_replay_export writes it, read through the inbox a slice at a time, POSTed to the
// agent; with the URL '' it comes back as `ring` instead (the site's Save session button, #277), and with no URL it is not read at all.
function exportReplay({ exports, memory }) {
  const bytes = new Uint8Array(exports.jui_web_replay_size());
  for (let offset = 0, count = 1; offset < bytes.length && count > 0; offset += count) {
    count = exports.jui_web_replay_export(offset);
    bytes.set(new Uint8Array(memory.buffer, exports.jui_web_inbox(), count), offset);
  }
  return bytes;
}

export async function send(state, url, keepalive = false) {
  const records = state.exports.jui_web_replay_size;
  const bytes = records && url != null ? exportReplay(state) : null;
  if (!bytes || !url) return { type: 'replay', uploaded: false, reason: bytes ? 'kept' : records ? 'url' : 'off', bytes: bytes ? bytes.length : 0, ring: bytes };
  try {
    const response = await fetch(url, { method: 'POST', body: bytes, keepalive });
    return { type: 'replay', uploaded: response.ok, reason: response.ok ? 'ok' : `http ${response.status}`, bytes: bytes.length };
  } catch {
    return { type: 'replay', uploaded: false, reason: 'fetch', bytes: bytes.length };
  }
}
