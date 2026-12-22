// A tiny local file server for the city wallpaper preview: the page loads its
// rules as a module, which browsers only allow over http.
//
// It answers this Mac's own browser only, and serves two folders only: the
// preview's page and rules (this folder) and the built layers. A request that
// names any other host is refused, so a web page elsewhere can't point its own
// name at this port and read files through the browser.
//
//   node tools/wallpaper/city/sim/serve.mjs   then open
//   http://127.0.0.1:8766/tools/wallpaper/city/sim/index.html
import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { extname, join, normalize, dirname, sep } from "node:path";
import { fileURLToPath } from "node:url";

const served = ["tools/wallpaper/city/sim", "build/wallpaper/city"];
const types = { ".html": "text/html", ".mjs": "text/javascript", ".js": "text/javascript", ".json": "application/json", ".png": "image/png", ".jpg": "image/jpeg" };

// Whether a request's Host header names this Mac and this port.
export function hostAllowed(host, port) {
  if (typeof host !== "string") return false;
  const name = host.toLowerCase();
  return name === `127.0.0.1:${port}` || name === `localhost:${port}`;
}

// The file a request asks for, or null when it is outside the served folders.
export function fileFor(root, url) {
  let path;
  try {
    path = normalize(decodeURIComponent(new URL(url, "http://localhost").pathname));
  } catch {
    return null;
  }
  const file = join(root, path);
  for (const folder of served) {
    if (file.startsWith(join(root, folder) + sep)) return file;
  }
  return null;
}

function start() {
  const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..", "..", "..");
  const port = Number(process.env.PORT || 8766);
  createServer(async (request, response) => {
    const file = hostAllowed(request.headers.host, port) ? fileFor(root, request.url) : null;
    if (!file) {
      response.writeHead(403).end();
      return;
    }
    try {
      const body = await readFile(file);
      response.writeHead(200, { "content-type": types[extname(file)] || "application/octet-stream", "cache-control": "no-store" });
      response.end(body);
    } catch {
      response.writeHead(404).end("not found");
    }
  }).listen(port, "127.0.0.1", () => console.log(`city preview: http://127.0.0.1:${port}/tools/wallpaper/city/sim/index.html`));
}

// Started only when run directly, so the tests can import the rules above.
if (process.argv[1] && fileURLToPath(import.meta.url) === process.argv[1]) start();
