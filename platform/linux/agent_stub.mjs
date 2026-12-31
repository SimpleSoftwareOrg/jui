// platform/linux/agent_stub.mjs: an agent that sends one screen and then goes or stays, for disconnect.sh and disconnect_cost.sh.
//   node agent_stub.mjs socket PATH close|hold READY ACCEPTED [TEXT ROWS]   listens on a Unix socket for one window
//   node agent_stub.mjs http PORT_FILE close|hold ACCEPTED [REPLAY]         listens on a port of its own; GET gives the screen, a POST to /replay is noted
// close: ends the connection right behind the screen. hold: keeps it until the window goes or this program is ended.
// READY, PORT_FILE, ACCEPTED (the screen was sent) and REPLAY are files that this program writes.
import { writeFileSync } from "node:fs";
import { createServer } from "node:net";

const [kind, place, mode, ...rest] = process.argv.slice(2);
const line = (message) => `${JSON.stringify({ version: "1.0", ...message })}\n`;
const text = (id, words) => ({ id, component: "Text", text: words });

function plainScreen() {
  return line({ createSurface: { surfaceId: "main", components: [{ id: "root", component: "Column", children: ["title"] }, text("title", "Ready")] } });
}

function rowsScreen(words, rows) {
  const ids = Array.from({ length: rows + 1 }, (_, index) => `line${index}`);
  const column = { id: "root", component: "Column", children: ids };
  const components = rows > 0 ? [column, ...ids.map((id, index) => text(id, index ? `Row ${index}` : words))] : [text("root", words)];
  return line({ createSurface: { surfaceId: "main", catalogId: "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json" } })
    + line({ updateComponents: { surfaceId: "main", components } });
}

function onSocket([ready, accepted, words, rows]) {
  const server = createServer((peer) => {
    server.close();
    peer.on("error", () => peer.destroy());
    peer.on("close", () => console.log("done"));
    peer.resume();
    peer.write(words ? rowsScreen(words, Number(rows ?? 0)) : plainScreen(), () => {
      writeFileSync(accepted, "accepted\n");
      if (mode === "close") peer.end();
    });
  });
  server.listen(place, () => writeFileSync(ready, "ready\n"));
}

function answer(peer, head, [accepted, replay]) {
  if (head.startsWith("GET ")) {
    const extra = mode === "close" ? "Content-Length: 999999" : "Connection: keep-alive";
    peer.write(`HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson\r\n${extra}\r\n\r\n${plainScreen()}`, () => {
      writeFileSync(accepted, "accepted\n");
      if (mode === "close") peer.end();
    });
  } else if (replay && /^POST [^\r]*\/replay/.test(head)) {
    writeFileSync(replay, "replay\n");
  }
}

function onPort(files) {
  const server = createServer((peer) => {
    let head = "";
    peer.on("error", () => peer.destroy());
    peer.on("data", (bytes) => {
      const known = head.includes("\r\n\r\n");
      if (known) return;
      head += bytes.toString("latin1");
      if (head.includes("\r\n\r\n")) answer(peer, head, files);
    });
  });
  server.listen(0, "127.0.0.1", () => writeFileSync(place, `${server.address().port}\n`));
}

if (!["close", "hold"].includes(mode) || !["socket", "http"].includes(kind)) {
  console.error("usage: agent_stub.mjs socket PATH close|hold READY ACCEPTED [TEXT ROWS] | http PORT_FILE close|hold ACCEPTED [REPLAY]");
  process.exit(2);
}
if (kind === "socket") onSocket(rest);
else onPort(rest);
