// Kaps's TLS and HTTPS client against local servers. The host build of
// kaps-fetch (Mbed TLS, built for the Mac) talks to Node TLS servers that use
// certificates made fresh by `openssl` for each run, so nothing touches the
// network. Needs OpenSSL 3.4 or newer on PATH for the expired certificate.
import { test, before, after } from "node:test";
import assert from "node:assert/strict";
import { execFile, spawnSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { promisify } from "node:util";
import tls from "node:tls";
import https from "node:https";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const FETCH = join(root, "build/host/kaps-fetch");
const run = promisify(execFile);

let dir;
const servers = [];
const file = (name) => join(dir, name);
const openssl = (...args) => {
  const r = spawnSync("openssl", args, { cwd: dir, encoding: "utf8" });
  assert.equal(r.status, 0, `openssl ${args.join(" ")}:\n${r.stderr}`);
};

/* A P-256 key and a certificate signed by `ca` (or self-signed when ca is null). */
function cert(name, subject, { ca = null, san = null, isCA = false, client = false, dates = null } = {}) {
  const ext = [];
  if (isCA) ext.push("basicConstraints=critical,CA:TRUE", "keyUsage=critical,keyCertSign,cRLSign");
  else ext.push("basicConstraints=critical,CA:FALSE", `extendedKeyUsage=${client ? "clientAuth" : "serverAuth"}`);
  if (san) ext.push(`subjectAltName=${san}`);
  writeFileSync(file(`${name}.ext`), ext.join("\n") + "\n");
  openssl("req", "-new", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes",
    "-keyout", `${name}.key`, "-out", `${name}.csr`, "-subj", subject);
  const sign = ca ? ["-CA", `${ca}.pem`, "-CAkey", `${ca}.key`] : ["-key", `${name}.key`];
  const validity = dates ? ["-not_before", dates[0], "-not_after", dates[1]] : ["-days", "30"];
  openssl("x509", "-req", "-in", `${name}.csr`, ...sign, ...validity, "-sha256", "-extfile", `${name}.ext`, "-out", `${name}.pem`);
}

const pem = (name) => readFileSync(file(`${name}.pem`));
const key = (name) => readFileSync(file(`${name}.key`));

/* Starts a server and returns its https://localhost:<port>/ URL. */
async function serve(server) {
  servers.push(server);
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  return `https://localhost:${server.address().port}/`;
}

function tlsServer(options, onSecure) {
  const server = tls.createServer({ key: key("server"), cert: pem("server"), ...options }, onSecure ?? ((socket) => {
    socket.on("data", () => socket.end("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok"));
    socket.on("error", () => {});
  }));
  // Without a listener Node resets the connection before its alert goes out.
  // With one it sends the alert and closes, as the platform's Caddy does.
  server.on("tlsClientError", () => {});
  return server;
}

/* Runs kaps-fetch and returns its JSON line. */
async function fetch(url, ...args) {
  try {
    const { stdout } = await run(FETCH, ["--ca", file("ca.pem"), "--timeout", "5000", ...args, url]);
    return JSON.parse(stdout);
  } catch (e) {
    if (e.stdout) return JSON.parse(e.stdout);
    throw e;
  }
}

before(() => {
  const r = spawnSync("make", ["-s", "build/host/kaps-fetch"], { cwd: root, encoding: "utf8" });
  assert.equal(r.status, 0, `make build/host/kaps-fetch failed:\n${r.stdout}\n${r.stderr}`);
  dir = mkdtempSync(join(tmpdir(), "kaps-tls-"));
  cert("ca", "/CN=Kaps Test CA", { isCA: true });
  cert("server", "/CN=localhost", { ca: "ca", san: "DNS:localhost" });
  cert("wronghost", "/CN=wrong.example", { ca: "ca", san: "DNS:wrong.example" });
  cert("expired", "/CN=localhost", { ca: "ca", san: "DNS:localhost", dates: ["20200101000000Z", "20200201000000Z"] });
  cert("otherca", "/CN=Some Other CA", { isCA: true });
  cert("untrusted", "/CN=localhost", { ca: "otherca", san: "DNS:localhost" });
  cert("clientca", "/CN=Kaps Test Client CA", { isCA: true });
  cert("client", "/CN=kaps-test", { ca: "clientca", client: true });
});

after(() => {
  for (const s of servers) s.close();
  if (dir) rmSync(dir, { recursive: true, force: true });
});

test("connects to a TLS 1.2 server and reads its reply", async () => {
  const url = await serve(tlsServer({ minVersion: "TLSv1.2", maxVersion: "TLSv1.2" }));
  const r = await fetch(url);
  assert.equal(r.error, "ok", r.message);
  assert.equal(r.tls, "TLSv1.2");
  assert.equal(r.status, 200);
  assert.equal(r.body, "ok");
});

test("connects to a TLS 1.3 server", async () => {
  const url = await serve(tlsServer({ minVersion: "TLSv1.3" }));
  const r = await fetch(url);
  assert.equal(r.error, "ok", r.message);
  assert.equal(r.tls, "TLSv1.3");
});

test("refuses a certificate from a CA it doesn't trust", async () => {
  const url = await serve(tlsServer({ key: key("untrusted"), cert: pem("untrusted") }));
  assert.equal((await fetch(url)).error, "cert-untrusted");
});

test("refuses a certificate for another host name", async () => {
  const url = await serve(tlsServer({ key: key("wronghost"), cert: pem("wronghost") }));
  assert.equal((await fetch(url)).error, "cert-hostname");
});

test("refuses an expired certificate", async () => {
  const url = await serve(tlsServer({ key: key("expired"), cert: pem("expired") }));
  assert.equal((await fetch(url)).error, "cert-expired");
});

test("refuses a server that only speaks TLS 1.1", async () => {
  const url = await serve(tlsServer({ minVersion: "TLSv1.1", maxVersion: "TLSv1.1", ciphers: "DEFAULT@SECLEVEL=0" }));
  assert.equal((await fetch(url)).error, "tls-version");
});

test("presents a client certificate to a server that requires one", async () => {
  const url = await serve(tlsServer({ requestCert: true, rejectUnauthorized: true, ca: pem("clientca") }));
  const r = await fetch(url, "--cert", file("client.pem"), "--key", file("client.key"));
  assert.equal(r.error, "ok", r.message);
});

test("reports a missing client certificate to a server that requires one", async () => {
  for (const maxVersion of ["TLSv1.2", "TLSv1.3"]) {
    const url = await serve(tlsServer({ requestCert: true, rejectUnauthorized: true, ca: pem("clientca"), maxVersion }));
    assert.equal((await fetch(url)).error, "client-cert-required", `with ${maxVersion}`);
  }
});

test("reports client certificate files that can't be read", async () => {
  const url = await serve(tlsServer({}));
  assert.equal((await fetch(url, "--cert", file("missing.pem"), "--key", file("client.key"))).error, "client-cert-files");
});

test("GETs a JSON reply with Content-Length", async () => {
  const url = await serve(https.createServer({ key: key("server"), cert: pem("server") }, (req, res) => {
    const body = JSON.stringify({ path: req.url, agent: req.headers["user-agent"] });
    res.writeHead(200, { "Content-Type": "application/json", "Content-Length": Buffer.byteLength(body) });
    res.end(body);
  }));
  const r = await fetch(`${url}v1/x?q=1`);
  assert.equal(r.error, "ok", r.message);
  assert.equal(r.contentType, "application/json");
  const body = JSON.parse(r.body);
  assert.equal(body.path, "/v1/x?q=1");
  assert.match(body.agent, /^Kaps\//);
});

test("POSTs JSON and reads a chunked reply", async () => {
  const url = await serve(https.createServer({ key: key("server"), cert: pem("server") }, (req, res) => {
    let got = "";
    req.on("data", (d) => (got += d));
    req.on("end", () => {
      res.writeHead(201, { "Content-Type": "application/json" });
      res.write('{"echo":');
      setTimeout(() => res.end(`${got},"method":"${req.method}"}`), 20);
    });
  }));
  const r = await fetch(url, "--method", "POST", "--header", "Content-Type: application/json", "--body", '{"a":"é"}');
  assert.equal(r.error, "ok", r.message);
  assert.equal(r.status, 201);
  assert.deepEqual(JSON.parse(r.body), { echo: { a: "é" }, method: "POST" });
});

test("gives up on a server that never answers", async () => {
  const url = await serve(tlsServer({}, (socket) => socket.on("error", () => {})));
  const started = Date.now();
  const r = await fetch(url, "--timeout", "1000");
  assert.equal(r.error, "timeout");
  assert.ok(Date.now() - started < 4000, "the timeout took too long");
});
