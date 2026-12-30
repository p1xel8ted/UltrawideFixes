// Separate lifetime budgets. Reserve before writing so concurrent submissions
// and interrupted writes can't exceed the cap. Deletions don't refill it.
const R2 = { id: 1, limit: 7500 };
const D1 = { id: 2, limit: 250 };
const MAX_BYTES = 1_000_000;
const MAX_SIDE = 2560;

export class ScreenshotError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}

function storage(env) {
  if (env.SHOTS) return R2;
  return env.D1_SCREENSHOTS === "true" ? D1 : null;
}

export async function uploadsEnabled(env) {
  const target = storage(env);
  if (!target) return false;
  const row = await env.DB.prepare("SELECT uploads FROM screenshot_budget WHERE id = ?")
    .bind(target.id).first();
  return !row || row.uploads < target.limit;
}

// Check JPEG frame and scan headers without decoding pixels in the Worker.
function validJpeg(bytes) {
  if (bytes[0] !== 0xff || bytes[1] !== 0xd8 || bytes.at(-2) !== 0xff || bytes.at(-1) !== 0xd9) return false;
  const word = (i) => bytes[i] * 256 + bytes[i + 1];
  let frame = false;
  let i = 2;
  while (i + 4 < bytes.length) {
    if (bytes[i++] !== 0xff) return false;
    while (bytes[i] === 0xff) i++;
    const marker = bytes[i++];
    const length = word(i);
    if (length < 2 || i + length >= bytes.length - 2) return false;
    if (marker === 0xda) return frame && length >= 8 && length === 6 + 2 * bytes[i + 2];
    if (marker >= 0xc0 && marker <= 0xcf && marker !== 0xc4) {
      if (frame || marker > 0xc2 || bytes[i + 2] !== 8 || length < 11 || length !== 8 + 3 * bytes[i + 7]) return false;
      const height = word(i + 3);
      const width = word(i + 5);
      if (!height || !width || height > MAX_SIDE || width > MAX_SIDE) return false;
      frame = true;
    }
    i += length;
  }
  return false;
}

export async function saveScreenshot(env, form) {
  const files = form.getAll("screenshot");
  if (!files.length) return null;
  const target = storage(env);
  if (!target) throw new ScreenshotError(503, "Remove the screenshot to submit this request.");
  const file = files[0];
  if (files.length !== 1 || file.type !== "image/jpeg") throw new ScreenshotError(400, "Choose one JPEG screenshot.");
  if (file.size > MAX_BYTES) throw new ScreenshotError(413, "The screenshot must be 1 MB or smaller.");
  const bytes = new Uint8Array(await file.arrayBuffer());
  if (!validJpeg(bytes)) throw new ScreenshotError(400, "Choose a valid JPEG up to 2560 pixels on each side.");

  const result = await env.DB.prepare(`
    INSERT INTO screenshot_budget (id, uploads) VALUES (?, 1)
    ON CONFLICT(id) DO UPDATE SET uploads = uploads + 1 WHERE uploads < ?
  `).bind(target.id, target.limit).run();
  if (!result.meta.changes) throw new ScreenshotError(503, "Screenshot storage is full. Remove the screenshot to submit.");

  const key = crypto.randomUUID();
  if (target === R2) {
    await env.SHOTS.put(key, bytes, { httpMetadata: { contentType: "image/jpeg" } });
    return key;
  }
  // D1 bindings serialize BLOBs as arrays of individual numbers. Base64 keeps
  // the transfer compact and fits even a 1 MB image in D1's 2 MB row limit.
  await env.DB.prepare("INSERT INTO screenshots (key, data) VALUES (?, ?)").bind(key, bytes.toBase64()).run();
  return "d1:" + key;
}

export async function deleteScreenshot(env, key) {
  if (!key) return;
  if (key.startsWith("d1:")) {
    await env.DB.prepare("DELETE FROM screenshots WHERE key = ?").bind(key.slice(3)).run();
  } else {
    await env.SHOTS.delete(key);
  }
}

// Called only after the admin API has authenticated the moderator. The stored
// prefix keeps older screenshots accessible when new uploads move to R2.
export async function getScreenshot(env, key) {
  let body;
  if (key?.startsWith("d1:")) {
    const row = await env.DB.prepare("SELECT data FROM screenshots WHERE key = ?").bind(key.slice(3)).first();
    if (row) body = Uint8Array.fromBase64(row.data);
  } else if (key) {
    body = (await env.SHOTS.get(key))?.body;
  }
  if (!body) throw new ScreenshotError(404, "Screenshot not found.");
  return new Response(body, {
    headers: {
      "Content-Type": "image/jpeg",
      "Cache-Control": "private, no-store",
      "X-Content-Type-Options": "nosniff",
      "Content-Security-Policy": "default-src 'none'; sandbox",
      "Cross-Origin-Resource-Policy": "same-origin",
    },
  });
}
