// Earlier requests stored screenshots in D1 (keys prefixed with "d1:") or R2.
export class ScreenshotError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}

export async function deleteScreenshot(env, key) {
  if (!key) return;
  if (key.startsWith("d1:")) {
    await env.DB.prepare("DELETE FROM screenshots WHERE key = ?").bind(key.slice(3)).run();
  } else {
    await env.SHOTS.delete(key);
  }
}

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
