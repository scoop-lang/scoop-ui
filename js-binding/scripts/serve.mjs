import { createServer } from "node:http"
import { readFile } from "node:fs/promises"
import { resolve, extname, sep } from "node:path"
import { fileURLToPath } from "node:url"
const port = Number(process.env.PORT || 4280)
const types = {
  ".mjs": "text/javascript",
  ".js": "text/javascript",
  ".css": "text/css",
  ".html": "text/html; charset=utf-8",
  ".svg": "image/svg+xml",
  ".json": "application/json",
  ".wasm": "application/wasm",
  ".woff2": "font/woff2",
  ".ttf": "font/ttf",
}
export function site(base = resolve("dist/site")) {
  return createServer(async (req, res) => {
    try {
      const url = new URL(req.url, "http://localhost")
      const file = resolve(
        base,
        url.pathname === "/" ? "index.html" : "." + decodeURIComponent(url.pathname),
      )
      if (!file.startsWith(base + sep)) throw Error()
      const data = await readFile(file)
      res.writeHead(200, {
        "Content-Type": types[extname(file)] || "application/octet-stream",
        "Cache-Control": "no-cache",
      })
      res.end(data)
    } catch {
      res.writeHead(404)
      res.end("Not found")
    }
  })
}
if (process.argv[1] === fileURLToPath(import.meta.url))
  site().listen(port, "127.0.0.1", () => console.log("Orbit Press   http://127.0.0.1:" + port))
