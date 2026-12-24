#include <emscripten.h>
#include <stdint.h>

/* A wasm mount owns its canvas. Never pick the first canvas in the document. */
EM_JS(int, printing_web_check, (), {
  const host = Module["scoopWindow"];
  const win = host?.canvas?.ownerDocument?.defaultView;
  return !!(win && !host.closed && host.canvas.isConnected && win.Blob &&
            win.URL?.createObjectURL && win.URL?.revokeObjectURL);
});

/* 1 = handed off, 2 = choose an explicit link, 3 = no activation, 4 = busy.
   Never infer submission from an opened viewer, a download, or afterprint. */
EM_JS(int, printing_web_open, (const uint8_t *bytes, int size,
                             const uint8_t *name, int length, int download), {
  const host = Module["scoopWindow"];
  const doc = host?.canvas?.ownerDocument;
  const win = doc?.defaultView;
  if (!win || host.closed || !host.canvas.isConnected || !doc.body) return 0;
  if (host.printLinks || (host.printPages && !host.printPages.finished)) return 4;
  if (win.navigator.userActivation?.isActive === false) return 3;
  const delayRelease = (owner, url) => {
    const timer = owner.setTimeout(() => {
      owner.removeEventListener("pagehide", dispose);
      owner.URL.revokeObjectURL(url);
    }, 60000);
    const dispose = () => {
      owner.clearTimeout(timer);
      owner.URL.revokeObjectURL(url);
    };
    owner.addEventListener("pagehide", dispose, {once:true});
  };
  try {
    // Both borrowed pointers expire on return. A Blob snapshots its input.
    const pdf = new win.Blob([HEAPU8.subarray(bytes, bytes+size)], {type:"application/pdf"});
    const title = new TextDecoder().decode(HEAPU8.subarray(name, name+length));
    let filename = "";
    for (const ch of title) {
      if (filename.length >= 96) break;
      const code = ch.codePointAt(0);
      if (code >= 32 && code !== 127 && code !== 92 &&
          (code < 8234 || code > 8238) && !'/:*?"<>|'.includes(ch)) filename += ch;
    }
    filename = filename.trim() || "Document";
    if (!filename.toLowerCase().endsWith(".pdf")) filename += ".pdf";
    const link = (root, url, save) => {
      const a = root.ownerDocument.createElement("a");
      a.textContent = save ? "下载 PDF" : "打开 PDF";
      a.href = url;
      if (save) a.download = filename;
      a.rel = "noopener noreferrer";
      a.target = "_blank";
      root.append(a);
      return a;
    };

    if (download) {
      const url = win.URL.createObjectURL(pdf);
      try {
        const a = link(doc.body, url, true);
        a.hidden = true;
        try { a.click(); } finally { a.remove(); }
        return 1;
      } finally {
        // Even an explicit click may be consumed asynchronously.
        delayRelease(win, url);
      }
    }

    // The viewer owns its Blob URL, so closing the Scoop app cannot break it.
    if (win.navigator.pdfViewerEnabled !== false) {
      let popup, url;
      try {
        popup = win.open("about:blank", "_blank");
        if (popup) {
          popup.opener = null;
          const page = popup.document;
          page.title = title;
          page.documentElement.lang = "zh";
          page.body.style.cssText = "margin:0;display:flex;flex-direction:column;height:100vh";
          const bar = page.createElement("nav");
          bar.style.cssText = "display:flex;gap:1.5em;padding:.75em 1em";
          page.body.append(bar);
          url = popup.URL.createObjectURL(pdf);
          link(bar, url, false);
          link(bar, url, true);
          const viewer = page.createElement("embed");
          viewer.type = "application/pdf";
          viewer.title = title;
          viewer.style.cssText = "width:100%;flex:1;min-height:0";
          viewer.src = url;
          page.body.append(viewer);
          popup.addEventListener("pagehide", e => {
            if (!e.persisted) popup.URL.revokeObjectURL(url);
          });
          return 1;
        }
      } catch (_) {
        try { if (url) popup.URL.revokeObjectURL(url); popup?.close(); } catch (_) {}
      }
    }

    // Blocked popup, disabled viewer or restricted iframe. Preserve a usable
    // download link without starting another transfer on behalf of the user.
    const panel = doc.createElement("dialog");
    panel.setAttribute("aria-label", "打开或下载 PDF");
    const heading = doc.createElement("p");
    heading.textContent = title;
    panel.append(heading);
    const url = win.URL.createObjectURL(pdf);
    let used = false;
    const close = () => {
      if (host.printLinks !== close) return;
      host.printLinks = null;
      win.removeEventListener("pagehide", close);
      panel.remove();
      if (used) delayRelease(win, url);
      else win.URL.revokeObjectURL(url);
    };
    host.printLinks = close;
    try {
      const links = doc.createElement("div");
      links.style.cssText = "display:flex;gap:1.5em;align-items:center";
      panel.append(links);
      for (const save of [false, true]) {
        link(links, url, save).addEventListener("click", () => { used = true; });
      }
      const back = doc.createElement("button");
      back.textContent = "返回";
      back.addEventListener("click", close);
      links.append(back);
      panel.addEventListener("close", close);
      win.addEventListener("pagehide", close);
      if (!host.printCleanup) {
        const detach = host.detach;
        host.detach = () => {
          try { host.printLinks?.(); } finally { detach?.call(host); }
        };
        host.printCleanup = true;
      }
      doc.body.append(panel);
      panel.showModal();
      return 2;
    } catch (_) {
      close();
      return 0;
    }
  } catch (_) {
    return 0;
  }
});

int scoop_printing_web_check(void) {
    return printing_web_check();
}

int scoop_printing_web_open(const uint8_t *bytes, int size,
                            const uint8_t *name, int length, int download) {
    return printing_web_open(bytes, size, name, length, download);
}

/* The print page is an independent same-origin window. Restrict this optional
   path to environments where modal and popup permissions can be established. */
EM_JS(int, printing_web_pages_supported, (), {
  const host = Module["scoopWindow"];
  const win = host?.canvas?.ownerDocument?.defaultView;
  if (!win || host.closed || !host.canvas.isConnected || !win.open || !win.print ||
      typeof win.navigator.userActivation?.isActive !== "boolean" ||
      !win.CSS?.supports("break-after", "page")) return 0;
  try {
    for (let w = win; w !== w.top; w = w.parent) {
      const frame = w.frameElement;
      if (!frame) return 0;
      if (frame.hasAttribute("sandbox") &&
          (!frame.sandbox.contains("allow-modals") ||
           !frame.sandbox.contains("allow-popups") ||
           !frame.sandbox.contains("allow-same-origin"))) return 0;
    }
    return 1;
  } catch (_) { return 0; }
});

/* A positive ticket belongs to this mount only. Nothing from the main canvas
   is copied. The print document contains only PDF print rasters and controls. */
EM_JS(int, printing_web_pages_begin, (int count, const uint8_t *name, int length), {
  const host = Module["scoopWindow"];
  const win = host.canvas.ownerDocument.defaultView;
  if (host.printLinks || host.printPages) return -1;
  if (win.navigator.userActivation?.isActive === false) return -2;
  if (count < 1 || count > 64 || length < 0 || length > 4096) return 0;
  const ticket = (host.printSequence || 0) + 1;
  if (ticket > 2147483647) return 0;
  host.printSequence = ticket;
  let popup;
  try {
    popup = win.open("about:blank", "_blank");
    if (!popup) return -2;
    popup.opener = null;
    const doc = popup.document;
    doc.documentElement.lang = "zh";
    doc.title = new TextDecoder().decode(HEAPU8.subarray(name, name + length));
    const style = doc.createElement("style");
    style.textContent =
      "@page{margin:0}*{box-sizing:border-box}html,body,main{margin:0;padding:0}" +
      "body{color:#17212b;background:#e9edf2;font:16px system-ui,sans-serif}" +
      "header{display:flex;align-items:center;gap:.75em;flex-wrap:wrap;position:sticky;" +
      "top:0;padding:.8em 1em;background:white;border-bottom:1px solid #d1d9e3}" +
      "header span{flex:1}button{border:1px solid #b9c4ce;border-radius:.45em;" +
      "padding:.5em .9em;color:inherit;background:white;font:inherit}" +
      "button:first-of-type{background:#1059b9;color:white;border-color:#1059b9}" +
      "button:disabled{opacity:.48}button:enabled{cursor:pointer}" +
      "section{background:white;margin:1em auto;overflow:hidden;break-inside:avoid}" +
      "canvas{display:block;width:100%;height:100%}" +
      "@media screen{section{max-width:calc(100% - 1em);height:auto!important;" +
      "box-shadow:0 1px 5px #aab2bd}canvas{height:auto}}" +
      "@media print{header{display:none!important}body{background:white}" +
      "section{margin:0;break-after:page;page-break-after:always;print-color-adjust:exact}" +
      "section:last-child{break-after:auto;page-break-after:auto}}";
    doc.head.append(style);
    if (!style.sheet) throw Error("disabled print stylesheet");
    const toolbar = doc.createElement("header");
    const message = doc.createElement("span");
    message.setAttribute("role", "status");
    message.textContent = "正在准备 0 / " + count + " 页";
    const printButton = doc.createElement("button");
    printButton.disabled = true;
    printButton.textContent = "打印此文档";
    const back = doc.createElement("button");
    back.textContent = "取消";
    toolbar.append(message, printButton, back);
    doc.body.append(toolbar);
    const pages = doc.createElement("main");
    // 1 = painting, 2 = waiting for user, 3 = handoff, 4 = cancelled, 5 = failed.
    const job = {ticket, count, state:1, page:0, y:0, remaining:24000000,
                 disposed:false, finished:false};
    const stop = (closeWindow) => {
      if (job.disposed) return;
      job.disposed = true;
      if (job.state !== 3 && job.state !== 5) job.state = 4;
      if (job.finished && host.printPages === job) host.printPages = null;
      win.removeEventListener("pagehide", leave);
      for (const canvas of pages.querySelectorAll("canvas"))
        canvas.width = canvas.height = 0;
      pages.remove();
      toolbar.remove();
      style.remove();
      job.context = null;
      // A user may have navigated the auxiliary window to a different site.
      try {
        popup.removeEventListener("pagehide", gone);
        popup.removeEventListener("afterprint", after);
        if (closeWindow && !popup.closed && popup.document === doc) popup.close();
      } catch (_) {}
    };
    const leave = () => stop(true);
    const gone = () => stop(false);
    const after = () => {
      // Only close a request already made by the explicit button. The event
      // does not indicate whether the user cancelled or submitted anything.
      if (job.state === 3) popup.setTimeout(leave, 0);
    };
    job.check = () => {
      try {
        if (!job.disposed && (popup.closed || popup.document !== doc)) gone();
      } catch (_) { gone(); }
      return job.state;
    };
    job.release = (force) => {
      job.finished = true;
      if (force || job.state !== 3) leave();
      if (job.disposed && host.printPages === job) host.printPages = null;
      return job.state === 3 ? 1 : 0;
    };
    back.addEventListener("click", leave);
    popup.addEventListener("pagehide", gone);
    popup.addEventListener("afterprint", after);
    win.addEventListener("pagehide", leave);
    printButton.addEventListener("click", event => {
      if (!event.isTrusted || !popup.navigator.userActivation?.isActive ||
          job.disposed || job.state !== 2 || printButton.disabled ||
          job.page !== count || pages.childElementCount !== count) return;
      const complete = [...pages.querySelectorAll("canvas")];
      if (complete.length !== count || complete.some(canvas =>
        !canvas.width || !canvas.height || canvas.getContext("2d").isContextLost?.())) {
        job.state = 5;
        leave();
        return;
      }
      job.state = 3;
      printButton.disabled = true;
      message.textContent = "已请求浏览器打印，请在浏览器中确认结果。";
      try { popup.print(); }
      catch (_) { job.state = 5; leave(); }
    });
    job.push = (page, pw, ph, width, height, first, rows, bytes, size) => {
      if (job.check() !== 1 || page !== job.page || page >= count || first !== job.y ||
          width < 1 || height < 1 || width > 8192 || height > 8192 ||
          rows < 1 || rows > 256 || first + rows > height ||
          size !== rows * width * 4 || size > 1048576 ||
          bytes < 0 || bytes + size > HEAPU8.length ||
          !Number.isFinite(pw) || !Number.isFinite(ph) ||
          pw < 1 || ph < 1 || Math.ceil(pw * 2) !== width ||
          Math.ceil(ph * 2) !== height) return 0;
      if (first === 0) {
        if (width * height > 8000000 || width * height > job.remaining) return 0;
        job.remaining -= width * height;
        const sheet = doc.createElement("section");
        const id = "sheet" + page;
        const physical = pw + "pt " + ph + "pt";
        if (page === 0) {
          job.physical = physical;
          style.sheet.insertRule("@page{margin:0;size:" + physical + "}", 0);
        } else if (job.physical !== physical && !popup.CSS.supports("page", id)) {
          return 0;
        }
        if (popup.CSS.supports("page", id)) {
          style.sheet.insertRule("@page " + id + "{margin:0;size:" + physical + "}", 0);
          sheet.style.page = id;
        }
        sheet.style.width = pw + "pt";
        sheet.style.height = ph + "pt";
        sheet.setAttribute("aria-label", "第 " + (page + 1) + " 页");
        const canvas = doc.createElement("canvas");
        canvas.width = width;
        canvas.height = height;
        job.context = canvas.getContext("2d", {alpha:false});
        if (!job.context || job.context.isContextLost?.()) return 0;
        canvas.addEventListener("contextlost", () => {
          if (!job.disposed && job.state < 3) { job.state = 5; leave(); }
        }, {once:true});
        job.pw = pw;
        job.ph = ph;
        sheet.append(canvas);
        pages.append(sheet);
      }
      const ctx = job.context;
      if (!ctx || ctx.canvas.width !== width || ctx.canvas.height !== height ||
          job.pw !== pw || job.ph !== ph || ctx.isContextLost?.()) return 0;
      // PdfRaster provides top-down opaque BGRA. The backing store holds a
      // private copy after this call, so the Wasm view can be released now.
      const strip = ctx.createImageData(width, rows);
      const out = strip.data;
      for (let i = 0; i < size; i += 4) {
        out[i] = HEAPU8[bytes + i + 2];
        out[i + 1] = HEAPU8[bytes + i + 1];
        out[i + 2] = HEAPU8[bytes + i];
        out[i + 3] = 255;
      }
      ctx.putImageData(strip, 0, first);
      job.y += rows;
      if (job.y === height) {
        job.context = null;
        job.y = 0;
        job.page++;
        message.textContent = "正在准备 " + job.page + " / " + count + " 页";
        if (job.page === count) {
          job.state = 2;
          // Publish every page together. During preparation a keyboard print
          // command cannot accidentally expose a partial document.
          doc.body.append(pages);
          Promise.resolve(doc.fonts?.ready).then(() => {
            if (job.disposed || job.state !== 2) return;
            message.textContent = "已准备 " + count + " 页，请确认打印。";
            back.textContent = "返回";
            printButton.disabled = false;
          }).catch(() => { job.state = 5; leave(); });
        }
      }
      return 1;
    };
    host.printPages = job;
    if (!host.printPagesCleanup) {
      const detach = host.detach;
      host.detach = () => {
        try { host.printPages?.release(true); } finally { detach?.call(host); }
      };
      host.printPagesCleanup = true;
    }
    return ticket;
  } catch (_) {
    try { popup?.close(); } catch (_) {}
    return 0;
  }
});

EM_JS(int, printing_web_pages_status, (int ticket), {
  const job = Module["scoopWindow"]?.printPages;
  return job?.ticket === ticket ? job.check() : 4;
});

EM_JS(int, printing_web_pages_push, (int ticket, int index, double pw, double ph,
      int width, int height, int first, int rows, const uint8_t *bytes, int size), {
  const job = Module["scoopWindow"]?.printPages;
  if (job?.ticket !== ticket) return 0;
  try { return job.push(index, pw, ph, width, height, first, rows, bytes, size); }
  catch (_) { return 0; }
});

EM_JS(int, printing_web_pages_end, (int ticket), {
  const job = Module["scoopWindow"]?.printPages;
  return job?.ticket === ticket ? job.release(false) : 0;
});

int scoop_printing_web_pages_supported(void) {
    return printing_web_pages_supported();
}

int scoop_printing_web_pages_begin(int count, const uint8_t *name, int length) {
    if (!printing_web_pages_supported()) return 0;
    return printing_web_pages_begin(count, name, length);
}

int scoop_printing_web_pages_status(int ticket) {
    return printing_web_pages_status(ticket);
}

int scoop_printing_web_pages_push(int ticket, int index, double pw, double ph,
                                 int width, int height, int first, int rows,
                                 const uint8_t *bytes, int size) {
    return printing_web_pages_push(ticket, index, pw, ph, width, height,
                                   first, rows, bytes, size);
}

int scoop_printing_web_pages_end(int ticket) {
    return printing_web_pages_end(ticket);
}
