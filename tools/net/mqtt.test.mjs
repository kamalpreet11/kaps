// Kaps's MQTT session against a small broker written here: Node's TLS server,
// the WebSocket upgrade, and just enough MQTT. The host build of kaps-mqtt is
// the client. Certificates are made fresh for each run; nothing leaves the Mac.
import { test, before, after } from "node:test";
import assert from "node:assert/strict";
import { spawn, spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import https from "node:https";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
let dir;
const cleanups = [];

before(() => {
  dir = mkdtempSync(join(tmpdir(), "kaps-mqtt-"));
  const openssl = (...args) => {
    const r = spawnSync("openssl", args, { cwd: dir, encoding: "utf8" });
    assert.equal(r.status, 0, r.stderr);
  };
  const newKey = ["-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes"];
  openssl("req", "-x509", ...newKey, "-keyout", "ca.key", "-out", "ca.pem", "-subj", "/CN=Test CA", "-days", "2");
  openssl("req", "-new", ...newKey, "-keyout", "server.key", "-out", "server.csr", "-subj", "/CN=localhost");
  writeFileSync(join(dir, "ext"), "basicConstraints=CA:FALSE\nsubjectAltName=DNS:localhost\n");
  openssl("x509", "-req", "-in", "server.csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial", "-days", "2", "-extfile", "ext", "-out", "server.pem");
});
after(() => {
  for (const clean of cleanups) clean();
  rmSync(dir, { recursive: true, force: true });
});

const frame = (payload, first = 0x82) => {
  const head = payload.length < 126 ? Buffer.from([first, payload.length])
    : payload.length < 65536 ? Buffer.from([first, 126, payload.length >> 8, payload.length & 255])
      : Buffer.concat([Buffer.from([first, 127, 0, 0, 0, 0]), Buffer.from([payload.length >>> 24, payload.length >> 16 & 255, payload.length >> 8 & 255, payload.length & 255])]);
  return Buffer.concat([head, payload]);
};
const field = (text) => Buffer.concat([Buffer.from([text.length >> 8, text.length & 255]), Buffer.from(text)]);
const packet = (first, body) => {
  const len = [];
  let n = body.length;
  do { len.push((n & 127) | (n > 127 ? 128 : 0)); n >>= 7; } while (n);
  return Buffer.concat([Buffer.from([first, ...len]), body]);
};
const publish = (topic, payload, id = 5) => packet(0x33, Buffer.concat([field(topic), Buffer.from([0, id]), Buffer.from(payload)]));

/* Starts a broker. `on(type, body, socket)` sees each client packet and may
 * answer; without an answer of its own the broker plays along. */
async function broker(on = () => false) {
  const seen = [];
  const server = https.createServer({ key: readFileSync(join(dir, "server.key")), cert: readFileSync(join(dir, "server.pem")) });
  server.on("upgrade", (req, socket) => {
    const accept = createHash("sha1").update(req.headers["sec-websocket-key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest("base64");
    socket.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${accept}\r\nSec-WebSocket-Protocol: mqtt\r\n\r\n`);
    socket.on("error", () => {});
    let raw = Buffer.alloc(0);
    socket.on("data", (data) => {
      raw = Buffer.concat([raw, data]);
      while (raw.length >= 6) {
        const long = (raw[1] & 127) === 126;
        const len = long ? raw.readUInt16BE(2) : raw[1] & 127;
        const at = long ? 4 : 2;
        if (raw.length < at + 4 + len) return;
        const mask = raw.subarray(at, at + 4);
        const body = Buffer.from(raw.subarray(at + 4, at + 4 + len)).map((b, i) => b ^ mask[i % 4]);
        const opcode = raw[0] & 15;
        raw = raw.subarray(at + 4 + len);
        if (opcode !== 2) { seen.push(`ws${opcode} ${opcode === 10 ? body : ""}`.trim()); continue; }
        const type = body[0] >> 4;
        seen.push({ type, text: body.toString("latin1") });
        if (on(type, body, socket)) continue;
        if (type === 1) socket.write(frame(Buffer.from([0x20, 2, 0, 0])));
        if (type === 8) socket.write(frame(Buffer.from([0x90, 3, body[2], body[3], 1])));
        if (type === 3) {
          const t = body.readUInt16BE(2);
          socket.write(frame(Buffer.from([0x40, 2, body[4 + t], body[5 + t]])));
        }
        if (type === 12) socket.write(frame(Buffer.from([0xd0, 0])));
      }
    });
  });
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  cleanups.push(() => { server.closeAllConnections(); server.close(); });
  return { seen, url: `https://localhost:${server.address().port}/` };
}

/* Runs the client; `line(text)` waits for a line that starts with `text`. */
function client(url, { password = "secret", keepAlive = 30 } = {}) {
  const child = spawn(join(root, "build/host/kaps-mqtt"), [join(dir, "ca.pem"), "kaps", password, String(keepAlive), url]);
  cleanups.push(() => child.kill());
  let out = "";
  const waiting = new Set();
  child.stdout.on("data", (d) => { out += d; for (const check of waiting) check(); });
  const line = (text) => new Promise((resolve, reject) => {
    const timer = setTimeout(() => reject(new Error(`no "${text}" in:\n${out}`)), 8000);
    const check = () => {
      const found = out.split("\n").slice(0, -1).find((l) => l.startsWith(text));
      if (found === undefined) return;
      clearTimeout(timer);
      waiting.delete(check);
      resolve(found);
    };
    waiting.add(check);
    check();
  });
  return { line, say: (text) => child.stdin.write(text + "\n"), end: () => child.stdin.end() };
}

/* Waits for something the broker sees a moment after the client says it. */
async function until(what, condition) {
  for (const end = Date.now() + 5000; Date.now() < end;) {
    if (condition()) return;
    await new Promise((resolve) => setTimeout(resolve, 5));
  }
  assert.fail(`never saw ${what}`);
}

test("logs in with a will, subscribes, publishes and hears the confirmation", async () => {
  const b = await broker();
  const c = client(b.url);
  await c.line("open");
  const connect = b.seen[0].text;
  assert.ok(connect.includes("kaps") && connect.includes("secret") && connect.includes("out/will") && connect.includes("gone"));
  assert.ok(b.seen[1].text.includes("in/#"));
  c.say("out/a hello");
  await c.line("confirmed 10");
  const sent = b.seen.find((p) => p.type === 3);
  assert.equal(sent.text.charCodeAt(0), 0x33, "QoS 1 and retained");
  assert.ok(sent.text.endsWith("hello"));
});

test("says goodbye when it closes", async () => {
  const b = await broker();
  const c = client(b.url);
  await c.line("open");
  c.end();
  await c.line("closed");
  await until("a disconnect", () => b.seen.some((p) => p.type === 14));
  await until("a WebSocket close", () => b.seen.includes("ws8"));
});

test("hears retained messages that come with the subscription, and acknowledges them", async () => {
  const b = await broker((type, body, socket) => {
    if (type !== 8) return false;
    socket.write(Buffer.concat([frame(publish("in/early", "one")), frame(Buffer.from([0x90, 3, body[2], body[3], 1]))]));
    return true;
  });
  const c = client(b.url);
  await c.line("open");
  await c.line("heard in/early one (retained)");
  await until("a puback", () => b.seen.some((p) => p.type === 4));
});

test("puts together a 64 KB message sent in parts with a ping between them", async () => {
  const b = await broker((type, body, socket) => {
    if (type !== 8) return false;
    socket.write(frame(Buffer.from([0x90, 3, body[2], body[3], 1])));
    const big = publish("in/big", Buffer.alloc(65536, 7));
    socket.write(frame(big.subarray(0, 30000), 0x02));
    socket.write(frame(Buffer.from("hey"), 0x89));
    socket.write(frame(big.subarray(30000, 66000 > big.length ? big.length : 66000), 0x80));
    return true;
  });
  const c = client(b.url);
  await c.line("heard in/big 65536 bytes");
  c.say("out/a x");
  await c.line("confirmed");
  await until("the ping's answer", () => b.seen.includes("ws10 hey"));
});

test("reports a refused login with the broker's code", async () => {
  const b = await broker((type, body, socket) => type === 1 && socket.end(frame(Buffer.from([0x20, 2, 0, 5]))) !== undefined);
  assert.equal(await client(b.url).line("failed"), "failed bad-reply 5");
});

test("reports a refused topic", async () => {
  const b = await broker((type, body, socket) => type === 8 && socket.write(frame(Buffer.from([0x90, 3, body[2], body[3], 0x80]))) !== undefined);
  assert.equal(await client(b.url).line("failed"), "failed bad-reply 0");
});

test("notices a connection that closes", async () => {
  const b = await broker((type, body, socket) => type === 3 && socket.destroy() !== undefined);
  const c = client(b.url);
  await c.line("open");
  c.say("out/a x");
  await c.line("lost io");
});

test("pings while idle, and gives up on a broker that stops answering", async () => {
  let pings = 0;
  const b = await broker((type) => type === 12 && ++pings > 1);
  const c = client(b.url, { keepAlive: 1 });
  await c.line("open");
  await c.line("lost timeout");
  assert.ok(pings >= 2);
});

test("refuses a server that isn't a WebSocket", async () => {
  const server = https.createServer({ key: readFileSync(join(dir, "server.key")), cert: readFileSync(join(dir, "server.pem")) }, (q, r) => r.end("hi"));
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  cleanups.push(() => { server.closeAllConnections(); server.close(); });
  assert.equal(await client(`https://localhost:${server.address().port}/`).line("failed"), "failed bad-reply 0");
});
