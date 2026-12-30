import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import test from "node:test";
import { Miniflare, convertV4MiniflareOptions } from "miniflare";
import { deleteScreenshot, getScreenshot, saveScreenshot, uploadsEnabled } from "../src/screenshots.js";

// A 1x1 JPEG produced by Chromium's canvas.toDataURL("image/jpeg").
const jpeg = Buffer.from(
  "/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAMCAgICAgMCAgIDAwMDBAYEBAQEBAgGBgUGCQgKCgkICQkKDA8MC" +
  "gsOCwkJDRENDg8QEBEQCgwSExIQEw8QEBD/2wBDAQMDAwQDBAgEBAgQCwkLEBAQEBAQEBAQEBAQEBAQEBAQEB" +
  "AQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBAQEBD/wAARCAABAAEDASIAAhEBAxEB/8QAFQABAQAAAAAAAAA" +
  "AAAAAAAAAAAn/xAAUEAEAAAAAAAAAAAAAAAAAAAAA/8QAFAEBAAAAAAAAAAAAAAAAAAAAAP/EABQRAQAAAAAA" +
  "AAAAAAAAAAAAAAD/2gAMAwEAAhEDEQA/AJVAA//Z",
  "base64",
);

function form(bytes = jpeg, type = "image/jpeg") {
  const data = new FormData();
  data.append("screenshot", new Blob([bytes], { type }), "ignored.jpg");
  return data;
}

test("screenshots are optional and disabled without a storage binding", async () => {
  assert.equal(await uploadsEnabled({}), false);
  assert.equal(await saveScreenshot({}, new FormData()), null);
  await deleteScreenshot({}, null);
  await assert.rejects(saveScreenshot({}, form()), { status: 503 });
});

test("invalid screenshots never reserve space or reach storage", async () => {
  const env = { SHOTS: {} };
  const multiple = form();
  multiple.append("screenshot", new Blob([jpeg], { type: "image/jpeg" }));
  const tooWide = Buffer.from(jpeg);
  tooWide.writeUInt16BE(2561, jpeg.indexOf(Buffer.from([0xff, 0xc0])) + 7);
  for (const invalid of [multiple, form(jpeg, "image/png"), form(tooWide), form(jpeg.subarray(0, -2)),
    form(new Uint8Array([0xff, 0xd8, 0xff, 0xd9])), form("invalid")]) {
    await assert.rejects(saveScreenshot(env, invalid), { status: 400 });
  }
  await assert.rejects(saveScreenshot(env, form(new Uint8Array(1_000_001))), { status: 413 });
});

test("D1 and R2 budgets are independent, atomic and retained across deletion", async (t) => {
  const runtime = new Miniflare(convertV4MiniflareOptions({
    compatibilityDate: "2026-11-01", modules: true, script: "export default {}",
    d1Databases: ["DB"], r2Buckets: ["SHOTS"],
  }));
  t.after(() => runtime.dispose());
  const DB = await runtime.getD1Database("DB");
  const schema = await readFile(new URL("../migrations/0001_requests.sql", import.meta.url), "utf8");
  await DB.exec(schema.slice(schema.indexOf("CREATE TABLE screenshot_budget")));
  const local = { DB, D1_SCREENSHOTS: "true" };
  const external = { ...local, SHOTS: await runtime.getR2Bucket("SHOTS") };
  assert.equal(await uploadsEnabled(local), true);
  await DB.exec("INSERT INTO screenshot_budget VALUES (1,7499), (2,249)");
  for (const env of [local, external]) {
    assert.equal(await uploadsEnabled(env), true);
    const attempts = await Promise.allSettled([saveScreenshot(env, form()), saveScreenshot(env, form())]);
    assert.equal(attempts.filter(a => a.status === "fulfilled").length, 1);
    assert.equal(attempts.find(a => a.status === "rejected").reason.status, 503);
    const key = attempts.find(a => a.status === "fulfilled").value;
    assert.equal(key.startsWith("d1:"), env === local);
    // Older D1 screenshots remain readable after switching to R2.
    const response = await getScreenshot(external, key);
    assert.equal(response.headers.get("Content-Type"), "image/jpeg");
    assert.match(response.headers.get("Cache-Control"), /no-store/);
    assert.deepEqual(Buffer.from(await response.arrayBuffer()), jpeg);
    await deleteScreenshot(external, key);
    await assert.rejects(getScreenshot(external, key), { status: 404 });
    assert.equal(await uploadsEnabled(env), false);
    assert.equal(await saveScreenshot(env, new FormData()), null);
  }
});
