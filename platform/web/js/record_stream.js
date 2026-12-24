import { inLine, recordLength } from './main.js';

// The transport of a page without a protocol: an agent that sends binary records and no JSON, as a Simple server does (J14, docs/plan.md). The same
// interface as transport.js, whose place it takes: such a page loads neither that nor protocol.wasm, and a page with a protocol does not load
// this. The records go on whole, in pieces the channel takes; an action goes to the page as its record.
const chunkBytes = 32768;

function cutter(send) {
  let carry = new Uint8Array(0);
  return (bytes) => {
    const joined = new Uint8Array(carry.length + bytes.length);
    joined.set(carry);
    joined.set(bytes, carry.length);
    let [from, end] = [0, 0];
    while (end + 4 <= joined.length && end + recordLength(joined, end) <= joined.length) {
      const length = recordLength(joined, end);
      if (end > from && end - from + length > chunkBytes) {
        send(joined.slice(from, end));
        from = end;
      }
      end += length;
    }
    if (end > from) send(joined.slice(from, end));
    carry = joined.slice(end);
  };
}

export function openTransport({ stream, send, onStatus }) {
  const stop = new AbortController();
  const forward = cutter(inLine({ send }));
  const run = async () => {
    const reader = (await fetch(stream, { signal: stop.signal })).body.getReader();
    for (let read = await reader.read(); !read.done; read = await reader.read()) forward(read.value);
    onStatus({ type: 'state', state: 'ended' });
  };
  run().catch((error) => { if (!stop.signal.aborted) throw error; });
  return { close: () => stop.abort(), sendActions: (bytes) => onStatus({ type: 'actions', records: bytes.slice() }) };
}
