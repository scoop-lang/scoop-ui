// Run with Node, Emscripten and Playwright installed. Uses isolated headless
// contexts and the real C bridge. No real queue, file download or print dialog.
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { readFileSync, mkdtempSync, rmSync, writeFileSync } from "node:fs";
import { createServer } from "node:http";
import { createRequire } from "node:module";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";

const { chromium, webkit, firefox } = createRequire(import.meta.url)("playwright");
const site = process.env.SCOOP_PRINT_WEB_SITE;
const folder = mkdtempSync(join(tmpdir(), "scoop-printing-web-"));
const c = fileURLToPath(new URL("../native/wasm/printing.c", import.meta.url));
function samplePdf() {
  const objects = [
    "<< /Type /Catalog /Pages 2 0 R >>",
    "<< /Type /Pages /Count 2 /Kids [3 0 R 4 0 R] /Resources << >> >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 440] /Contents 5 0 R >>",
    "<< /Type /Page /Parent 2 0 R /MediaBox [0 0 440 300] /Rotate 90 /Contents 6 0 R >>"
  ];
  for (const color of ["0 0 1", "1 0 0"]) {
    const stream = color + " rg 30 30 160 100 re f\n";
    objects.push("<< /Length " + stream.length + " >>\nstream\n" + stream + "endstream");
  }
  let data = "%PDF-1.4\n";
  let table = "xref\n0 7\n0000000000 65535 f \n";
  for (const [index, object] of objects.entries()) {
    table += String(data.length).padStart(10,"0") + " 00000 n \n";
    data += (index + 1) + " 0 obj\n" + object + "\nendobj\n";
  }
  return data + table + "trailer\n<< /Size 7 /Root 1 0 R >>\nstartxref\n" + data.length + "\n%%EOF\n";
}
const html = `<!DOCTYPE html><meta charset="utf-8">
<canvas></canvas><button id="open">打开</button><button id="save">下载</button>
<button id="pages">打印此文档</button>
<script type="module">
  import init from "./web.mjs";
  const m = await init();
  const canvas = document.querySelector("canvas");
  const host = m.scoopWindow = {canvas, detach() { this.detached = true; }};
  const payload = new TextEncoder().encode(${JSON.stringify(samplePdf())});
  const title = new TextEncoder().encode("<标题>/*.pdf");
  const data = m._malloc(payload.length), name = m._malloc(title.length);
  const invoke = (save) => {
    m.HEAPU8.set(payload, data);
    m.HEAPU8.set(title, name);
    const code = m._scoop_printing_web_open(data, payload.length, name, title.length, save);
    m.HEAPU8.fill(0, data, data+payload.length);
    return code;
  };
  const created = new Set();
  const create = URL.createObjectURL.bind(URL), revoke = URL.revokeObjectURL.bind(URL);
  URL.createObjectURL = obj => { const url = create(obj); created.add(url); return url; };
  URL.revokeObjectURL = url => { created.delete(url); revoke(url); };
  let requests = 0, downloads = 0;
  const open = window.open.bind(window);
  window.open = (...args) => { requests++; return window.block ? null : open(...args); };
  document.addEventListener("click", e => {
    if (e.target.download) { e.preventDefault(); downloads++; }
  });
  const check = () => m._scoop_printing_web_check();
  const strip = m._malloc(1048576);
  const begin = (count = 2) => m._scoop_printing_web_pages_begin(count, name, title.length);
  const push = (ticket, index, first, rows, w = 600, h = 880) => {
    const size = w * rows * 4;
    if (size <= 1048576) {
      const data = m.HEAPU8.subarray(strip, strip + size);
      for (let i = 0; i < size; i += 4) {
        data[i] = index ? 255 : 0;
        data[i + 1] = 0;
        data[i + 2] = index ? 0 : 255;
        data[i + 3] = 255;
      }
    }
    const result = m._scoop_printing_web_pages_push(ticket, index, w/2, h/2, w, h,
      first, rows, strip, size);
    m.HEAPU8.fill(0, strip, strip + 1048576);
    return result;
  };
  const page = (ticket,index) => {
    const w = index ? 800 : 600, h = index ? 560 : 880;
    for (let y = 0; y < h; y += 128)
      if (push(ticket,index,y,Math.min(128,h-y),w,h) !== 1) return false;
    return true;
  };
  window.print = () => { window.printedApp = true; };
  // Automation engines differ on whether the initial navigation counts as a gesture.
  Object.defineProperty(navigator, "userActivation", {value:{isActive:false}, configurable:true});
  window.probe = {
    invoke, check, host, created,
    status: () => [requests, downloads, created.size],
    initial: invoke(0), initialPages: begin(), begin, push, page,
    supported: m._scoop_printing_web_pages_supported,
    poll: m._scoop_printing_web_pages_status,
    end: m._scoop_printing_web_pages_end
  };
  delete navigator.userActivation;
  document.querySelector("#open").onclick = () => window.last = invoke(0);
  document.querySelector("#save").onclick = () => window.last = invoke(1);
  document.querySelector("#pages").onclick = () => {
    window.excessPages = begin(65);
    window.ticket = begin();
  };
</script>`;

const server = createServer((req, res) => {
  if (site && req.url.startsWith("/app/")) {
    const file = req.url.slice("/app/".length);
    if (!/^(index\.html|printing\.web\/[\w.-]+\.(?:mjs|wasm|json|ttf|otf))$/.test(file))
      return res.writeHead(404).end();
    const types = {
      html:"text/html;charset=utf-8", mjs:"text/javascript", wasm:"application/wasm",
      json:"application/json", ttf:"font/ttf", otf:"font/otf"
    };
    try {
      const data = readFileSync(join(site, file));
      res.writeHead(200, {"Content-Type":types[file.split(".").pop()]});
      return res.end(data);
    } catch {
      return res.writeHead(404).end();
    }
  }
  if (req.url === "/web.wasm" || req.url === "/web.mjs") {
    res.writeHead(200, {
      "Content-Type": req.url.endsWith(".mjs") ? "text/javascript" : "application/wasm"
    });
    return res.end(readFileSync(join(folder, req.url)));
  }
  res.writeHead(200, {"Content-Type":"text/html;charset=utf-8"});
  if (req.url === "/frame") return res.end('<iframe sandbox="allow-scripts allow-same-origin" src="/"></iframe>');
  res.end(html);
});

async function exercise(browser, url) {
  const page = await browser.newPage();
  page.setDefaultTimeout(7000);
  await page.goto(url);
  await page.waitForFunction(() => !!window.probe);
  assert.deepEqual(await page.evaluate(() => [probe.check(), probe.initial]), [1, 3]);
  await page.evaluate(() => { window.block = true; });
  await page.click("#open");
  assert.equal(await page.evaluate(() => window.last), 2);
  const links = page.locator("dialog a");
  assert.equal(await links.count(), 2);
  assert.equal(await links.nth(1).getAttribute("download"), "标题.pdf");
  assert.equal(await page.evaluate(() => probe.invoke(0)), 4);
  assert.equal(await links.first().evaluate(async a => (await fetch(a.href)).text()), samplePdf());
  await page.click("dialog button");
  assert.deepEqual(await page.evaluate(() => probe.status().slice(1)), [0,0]);
  await page.click("#save");
  assert.deepEqual(await page.evaluate(() => [window.last, ...probe.status().slice(1)]), [1,1,1]);
  await page.evaluate(() => window.dispatchEvent(new Event("pagehide")));
  assert.equal(await page.evaluate(() => probe.created.size), 0);

  // A missing built-in viewer must not force a download.
  await page.evaluate(() => {
    window.block = false;
    Object.defineProperty(navigator, "pdfViewerEnabled", {value:false, configurable:true});
  });
  await page.click("#open");
  assert.equal(await page.evaluate(() => window.last), 2);
  await page.evaluate(() => probe.host.detach());
  assert.equal(await page.locator("dialog").count(), 0);
  assert.equal(await page.evaluate(() => probe.created.size), 0);

  // Open a real popup, then verify the viewer owns the complete safe link.
  await page.goto(url);
  await page.waitForFunction(() => !!window.probe);
  await page.evaluate(() => {
    Object.defineProperty(navigator, "pdfViewerEnabled", {value:true, configurable:true});
  });
  const [popup] = await Promise.all([page.waitForEvent("popup"), page.click("#open")]);
  assert.equal(await page.evaluate(() => window.last), 1);
  assert.equal(await popup.locator("embed").getAttribute("type"), "application/pdf");
  assert.equal(await popup.evaluate(() => window.opener), null);
  assert.equal(await popup.locator("a").first().evaluate(async a => (await fetch(a.href)).text()), samplePdf());
  assert.equal(await popup.evaluate(() => {
    const link = document.querySelector("a").href;
    // Some engines keep the embedded PDF in their document cache. Verify
    // revocation of this URL directly, including the bfcache exception.
    const revoke = URL.revokeObjectURL.bind(URL);
    const revoked = [];
    URL.revokeObjectURL = value => { revoked.push(value); revoke(value); };
    window.dispatchEvent(new PageTransitionEvent("pagehide", {persisted:true}));
    if (revoked.length !== 0) return false;
    window.dispatchEvent(new PageTransitionEvent("pagehide", {persisted:false}));
    return revoked.length === 1 && revoked[0] === link;
  }), true);
  await popup.close();

  await page.goto(url + "frame");
  const frame = page.frameLocator("iframe");
  await frame.locator("#open").click();
  assert.equal(await frame.locator("dialog a").count(), 2);
  await frame.locator("dialog button").click();
  assert.equal(await frame.locator("#pages").evaluate(() => probe.supported()), 0);
  await frame.locator("#pages").click();
  assert.equal(await frame.locator("#pages").evaluate(() => window.ticket), 0);
  await page.close();
}

async function verifyPrintedPages(popup) {
  const bytes = await popup.pdf({printBackground:true, preferCSSPageSize:true});
  const contents = bytes.toString("latin1");
  const pages = contents.match(/\/Type\s*\/Page\b/g) || [];
  assert.equal(pages.length, 2, "no trailing blank sheet or partial document");
  const sizes = [...contents.matchAll(/\/MediaBox\s*\[\s*0\s+0\s+([\d.]+)\s+([\d.]+)\s*\]/g)];
  assert.equal(sizes.length, 2);
  for (const [i, [w,h]] of [[300,440],[400,280]].entries()) {
    assert.ok(Math.abs(+sizes[i][1] - w) < 1 && Math.abs(+sizes[i][2] - h) < 1,
      "unexpected physical page " + sizes[i][0]);
  }
  if (process.env.SCOOP_PRINT_TEST_OUTPUT)
    writeFileSync(process.env.SCOOP_PRINT_TEST_OUTPUT, bytes);
}

async function verifyPageContents(popup) {
  await popup.waitForFunction(() => document.querySelector("header button")?.disabled === false);
  assert.deepEqual(await popup.locator("main canvas").evaluateAll(all => all.map(canvas => {
    const ctx = canvas.getContext("2d");
    const at = y => [...ctx.getImageData(canvas.width / 2, y, 1, 1).data];
    return [canvas.width, canvas.height, at(2), at(canvas.height - 3)];
  })), [
    [600,880,[255,0,0,255],[255,0,0,255]],
    [800,560,[0,0,255,255],[0,0,255,255]]
  ]);
}

async function closeFromButton(popup, name) {
  const closed = popup.waitForEvent("close");
  // Firefox can report the page close while completing the same click.
  try {
    await popup.getByRole("button", {name, exact:true}).click({noWaitAfter:true});
  } catch (error) {
    if (!popup.isClosed()) throw error;
  }
  await closed;
}

async function exercisePages(browser, url, chromiumOutput) {
  const page = await browser.newPage();
  page.setDefaultTimeout(9000);
  await page.goto(url);
  await page.waitForFunction(() => !!window.probe);
  assert.deepEqual(await page.evaluate(() => [probe.supported(), probe.initialPages]), [1,-2]);
  await page.evaluate(() => { window.block = true; });
  await page.click("#pages");
  assert.deepEqual(await page.evaluate(() => [excessPages,ticket]), [0,-2]);
  await page.evaluate(() => { window.block = false; });
  const launch = async () => {
    const [popup] = await Promise.all([page.waitForEvent("popup"), page.click("#pages")]);
    popup.setDefaultTimeout(9000);
    await popup.evaluate(() => {
      window.calls = 0;
      window.print = () => { window.calls++; };
    });
    return popup;
  };
  const first = await launch();
  assert.equal(await first.locator("header button").first().isDisabled(), true);
  const retired = await page.evaluate(() => ticket);
  assert.deepEqual(await page.evaluate(() => [
    probe.begin(), probe.push(ticket,1,0,1), probe.push(ticket,0,0,1,8192,8192),
    probe.push(ticket,0,0,1,8194,128), probe.push(ticket,0,0,257),
    probe.push(ticket,0,0,33,8192,128), probe.page(ticket,0)
  ]), [-1,0,0,0,0,0,true]);
  assert.equal(await first.locator("main canvas").count(), 0);
  await closeFromButton(first, "取消");
  assert.deepEqual(await page.evaluate(() => [probe.poll(ticket),probe.end(ticket)]), [4,0]);

  const popup = await launch();
  assert.equal(await page.evaluate(old => probe.push(old,0,0,1),retired), 0);
  assert.equal(await page.evaluate(() => probe.page(ticket,0)), true);
  assert.equal(await popup.locator("header button").first().isDisabled(), true);
  await popup.evaluate(() => {
    Object.defineProperty(document.fonts, "ready", {
      value: new Promise(resolve => { window.finishFonts = resolve; })
    });
  });
  assert.equal(await page.evaluate(() => probe.page(ticket,1)), true);
  assert.equal(await popup.locator("header button").first().isDisabled(), true);
  await popup.evaluate(() => window.finishFonts());
  await verifyPageContents(popup);
  assert.equal(await page.evaluate(() => probe.poll(ticket)), 2);
  if (chromiumOutput) await verifyPrintedPages(popup);
  await popup.evaluate(() => {
    dispatchEvent(new Event("afterprint"));
    document.querySelector("header button").click();
  });
  assert.equal(await popup.evaluate(() => window.calls), 0);
  const confirm = popup.getByRole("button",{name:"打印此文档"});
  await confirm.click();
  assert.equal(await popup.evaluate(() => window.calls), 1);
  assert.equal(await confirm.isDisabled(), true);
  // A browser may never send afterprint. Keep the explicit return path.
  assert.deepEqual(await page.evaluate(() => [probe.poll(ticket),probe.end(ticket),!!window.printedApp]),
    [3,1,false]);
  await closeFromButton(popup, "返回");
  assert.equal(await page.evaluate(() => probe.host.printPages), null);

  const complete = async () => {
    const view = await launch();
    assert.equal(await page.evaluate(() => probe.page(ticket,0) && probe.page(ticket,1)), true);
    await verifyPageContents(view);
    return view;
  };
  // afterprint can clean up a request, but can never change its disposition.
  const handled = await complete();
  await handled.evaluate(() => window.print = () => dispatchEvent(new Event("afterprint")));
  await closeFromButton(handled, "打印此文档");
  assert.deepEqual(await page.evaluate(() => [probe.poll(ticket),probe.end(ticket)]), [3,1]);
  const failed = await complete();
  await failed.evaluate(() => window.print = () => { throw Error("blocked"); });
  await closeFromButton(failed, "打印此文档");
  assert.deepEqual(await page.evaluate(() => [probe.poll(ticket),probe.end(ticket)]), [5,0]);

  const pending = await launch();
  const closed = pending.waitForEvent("close");
  await page.evaluate(() => { probe.page(ticket,0); probe.host.detach(); });
  await page.waitForFunction(() => !probe.host.printPages);
  await closed;
  await page.close();
}

// Optional integration with examples/web. This uses the full Wasm GC app,
// controller and PDF reader. Only the final native print dialog is stubbed.
async function exerciseApplication(browser, url, chromiumOutput) {
  const page = await browser.newPage({viewport:{width:900,height:700}, acceptDownloads:false});
  page.setDefaultTimeout(25000);
  const errors = [];
  page.on("pageerror", error => errors.push(error.message));
  await page.addInitScript(() => {
    const open = window.open.bind(window);
    window.requests = 0;
    window.print = () => window.appPrint = true;
    window.open = (...args) => { window.requests++; return open(...args); };
    document.addEventListener("click", event => {
      if (event.target.download) { window.download = true; event.preventDefault(); }
    });
  });
  await page.goto(url + "app/index.html");
  const button = name => page.locator('[aria-label="' + name + '"]').first();
  const click = async name => {
    // Opening a new window can move keyboard focus away from the canvas.
    // Restore the user-facing app and let its newly added control finish layout.
    await page.bringToFront();
    await button(name).waitFor({state:"visible"});
    await page.evaluate(async () => {
      await new Promise(requestAnimationFrame);
      await new Promise(requestAnimationFrame);
    });
    // Use real pointer input on the app canvas at the accessible control bounds.
    const box = await button(name).boundingBox();
    assert.ok(box, "missing control " + name);
    await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
  };
  const enabled = () => page.waitForFunction(() => {
    const el = document.querySelector('[aria-label="打印此文档"]');
    return el && !el.closest('[aria-disabled="true"]');
  });
  const message = text => page.waitForFunction(value => document.body.innerText.includes(value), text);
  const launch = async () => {
    await enabled();
    const [popup] = await Promise.all([page.waitForEvent("popup"), click("打印此文档")]);
    popup.setDefaultTimeout(20000);
    popup.on("pageerror", error => errors.push(error.message));
    await popup.evaluate(() => {
      window.calls = 0;
      window.print = () => { window.calls++; };
    });
    return popup;
  };
  const popup = await launch();
  await verifyPageContents(popup);
  if (chromiumOutput) await verifyPrintedPages(popup);
  assert.equal(await popup.evaluate(() => window.calls), 0);
  await popup.getByRole("button", {name:"打印此文档"}).click();
  assert.equal(await popup.evaluate(() => window.calls), 1);
  await closeFromButton(popup, "返回");
  await message("已交给系统或浏览器处理");

  const denied = async (name, explanation) => {
    await click(name);
    await message(explanation);
    for (const action of ["打开 PDF 打印", "下载 PDF", "打印此文档"]) {
      assert.equal(await button(action).getAttribute("aria-disabled"), "true");
      await click(action);
    }
  };
  await denied("禁止打印", "打印权限受限");
  await click("超大页面");
  await enabled();
  await click("打印此文档");
  await message("超过浏览器分页预算");
  await denied("禁止外传", "禁止通过此面板");
  assert.deepEqual(await page.evaluate(() => [requests, !!window.download, !!window.appPrint]),
    [1,false,false]);

  await click("普通文档");
  const replaced = await launch();
  await Promise.all([replaced.waitForEvent("close"), click("禁止外传")]);
  await message("禁止通过此面板");
  await click("普通文档");
  const cancelled = await launch();
  await Promise.all([cancelled.waitForEvent("close"), click("取消")]);
  await message("已取消");
  const retired = await launch();
  await Promise.all([retired.waitForEvent("close"), page.goto("about:blank")]);
  assert.deepEqual(errors, []);
  await page.close();
}

try {
  execFileSync("emcc", [
    c, "--no-entry", "-sMODULARIZE=1", "-sEXPORT_ES6=1",
    "-sEXPORTED_FUNCTIONS=" + JSON.stringify(["_malloc", ...[
      "open","check","pages_supported","pages_begin","pages_status","pages_push","pages_end"
    ].map(name => "_scoop_printing_web_" + name)]),
    '-sEXPORTED_RUNTIME_METHODS=["HEAPU8"]', "-o", join(folder, "web.mjs")
  ]);
  await new Promise(resolve => server.listen(0, "127.0.0.1", resolve));
  const url = "http://127.0.0.1:" + server.address().port + "/";
  for (const engine of [chromium, firefox, webkit]) {
    const channel = engine === chromium ? process.env.CHROMIUM_CHANNEL : undefined;
    const browser = await engine.launch({headless:true, channel});
    try {
      await exercise(browser, url);
      await exercisePages(browser, url, engine === chromium);
      if (site) await exerciseApplication(browser, url, engine === chromium);
      console.log(engine.name(), browser.version(), "passed");
    } finally {
      await browser.close();
    }
  }
} finally {
  server.close();
  rmSync(folder, {recursive:true,force:true});
}
