import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import test from "node:test";
import { Miniflare, convertV4MiniflareOptions } from "miniflare";
import { deleteScreenshot, getScreenshot } from "../src/screenshots.js";

test("requests without screenshots need no storage binding", async () => {
  await deleteScreenshot({}, null);
  await assert.rejects(getScreenshot({}, null), { status: 404 });
});

test("older screenshots can still be viewed and removed from D1 and R2", async (t) => {
  const runtime = new Miniflare(convertV4MiniflareOptions({
    compatibilityDate: "2026-11-01", modules: true, script: "export default {}",
    d1Databases: ["DB"], r2Buckets: ["SHOTS"],
  }));
  t.after(() => runtime.dispose());
  const DB = await runtime.getD1Database("DB");
  const SHOTS = await runtime.getR2Bucket("SHOTS");
  const schema = await readFile(new URL("../migrations/0001_requests.sql", import.meta.url), "utf8");
  await DB.exec(schema.slice(schema.indexOf("CREATE TABLE screenshots")));
  const d1Image = Buffer.from([0xff, 0xd8, 1, 0xff, 0xd9]);
  const r2Image = Buffer.from([0xff, 0xd8, 2, 0xff, 0xd9]);
  await DB.prepare("INSERT INTO screenshots VALUES ('key', ?)").bind(d1Image.toString("base64")).run();
  await SHOTS.put("key", r2Image);
  const env = { DB, SHOTS };
  for (const [key, expected] of [["d1:key", d1Image], ["key", r2Image]]) {
    const response = await getScreenshot(env, key);
    assert.equal(response.headers.get("Content-Type"), "image/jpeg");
    assert.match(response.headers.get("Cache-Control"), /no-store/);
    assert.deepEqual(Buffer.from(await response.arrayBuffer()), expected);
    await deleteScreenshot(env, key);
    await assert.rejects(getScreenshot(env, key), { status: 404 });
  }
});
