import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { test } from "node:test";
import { Miniflare, convertV4MiniflareOptions, FormData, Response } from "miniflare";
import { unstable_splitSqlQuery } from "wrangler";

const api = "https://requests.example";
const site = "https://collection.example";
const moderator = crypto.randomUUID();
const authorization = "Bearer " + moderator;
const voter = crypto.randomUUID();
const migrations = new URL("../migrations/", import.meta.url);
const migration = readdirSync(migrations).filter(file => file.endsWith(".sql")).sort()
  .map(file => readFileSync(new URL(file, migrations), "utf8")).join("\n");
const example = {
  name: "A Game", store: "https://store.steampowered.com/app/42/", resolution: "3440 × 1440",
  antiCheat: "No", problem: "Zoomed in.", token: "request", voter,
};

async function setup(t) {
  const mf = new Miniflare(convertV4MiniflareOptions({
    name: "test-requests",
    modules: ["src/worker.js", "src/screenshots.js"].map(path => ({ type: "ESModule", path })),
    compatibilityDate: "2026-11-01",
    d1Databases: ["DB"],
    bindings: {
      SITE_ORIGIN: site, TURNSTILE_SECRET: crypto.randomUUID(), ADMIN_TOKEN: moderator, D1_SCREENSHOTS: "true",
    },
    async outboundService(request) {
      assert.equal(request.url, "https://challenges.cloudflare.com/turnstile/v0/siteverify");
      const token = new URLSearchParams(await request.text()).get("response");
      return Response.json({
        success: token !== "invalid",
        hostname: token === "elsewhere" ? "unrelated.example" : "collection.example",
        action: token === "elsewhere" ? "request" : token,
      });
    },
  }));
  t.after(() => mf.dispose());
  const db = await mf.getD1Database("DB");
  await db.batch(unstable_splitSqlQuery(migration).map(sql => db.prepare(sql)));

  async function call(path, options = {}, expected = 200) {
    const response = await mf.dispatchFetch(api + path, options);
    const text = await response.text();
    assert.equal(response.status, expected, text);
    return JSON.parse(text);
  }
  function submit(data = {}, status = 201) {
    const body = new FormData();
    for (const [name, value] of Object.entries({ ...example, ...data })) {
      if (value !== undefined) body.set(name, value);
    }
    return call("/requests", { method: "POST", headers: { origin: site }, body }, status);
  }
  function vote(id, voted, user = voter, status = 200) {
    return call(`/requests/${id}/vote`, {
      method: "POST", headers: { "Content-Type": "application/json", origin: site },
      body: JSON.stringify({ voted, voter: user, token: "vote" }),
    }, status);
  }
  function moderate(id, data, status = 200) {
    return call(`/admin/requests/${id}`, {
      method: data ? "PATCH" : "DELETE", headers: { authorization, "Content-Type": "application/json" },
      body: JSON.stringify(data),
    }, status);
  }
  return { mf, db, call, submit, vote, moderate };
}

test("anti-cheat requires a listed answer and saves it for moderation", async (t) => {
  const { call, submit } = await setup(t);
  for (const antiCheat of [undefined, "", "Maybe"]) await submit({ antiCheat }, 400);
  const answers = ["Yes", "Only in multiplayer", "No", "Not sure"];
  for (const [index, antiCheat] of answers.entries()) {
    const { id } = await submit({ name: `Game ${index}`, store: `https://example.org/${index}`, antiCheat });
    const entries = await call("/admin/requests", { headers: { authorization } });
    assert.equal(entries.find(entry => entry.id === id).antiCheat, antiCheat);
  }
});

test("moderation, anonymous voting, de-duplication and privacy", async (t) => {
  const { db, call, submit, vote, moderate } = await setup(t);
  const fixes = "https://example.org/old-fix stopped working with patch 2.";
  await submit({ fixes: "x".repeat(2001) }, 400);
  assert.deepEqual(await submit({ fixes }), { id: 1, status: "Pending" });
  await submit({ name: "Alternate name", store: example.store + "Game/?lang=en" }, 409);
  await submit({ name: "À-game", store: "https://example.org/other" }, 409);
  assert.deepEqual(await call("/requests"), { requests: [], uploads: true });
  await vote(1, true, voter, 409);
  const [entry] = await call("/admin/requests", { headers: { authorization } });
  assert.equal(entry.problem, example.problem);
  assert.equal(entry.fixes, fixes);
  assert.equal(entry.screenshot, false);
  assert.equal(entry.votes, 1);
  assert.notEqual((await db.prepare("SELECT voter FROM votes").first()).voter, voter);

  await moderate(1, { status: "Requested" });
  assert.deepEqual(await vote(1, true), { votes: 1, voted: true });
  assert.deepEqual(await vote(1, false), { votes: 0, voted: false });
  assert.deepEqual(await vote(1, false), { votes: 0, voted: false });
  await vote(1, true);
  await vote(1, true, crypto.randomUUID());
  await moderate(1, { status: "In progress" });
  assert.deepEqual((await call("/requests")).requests, [{ id: 1, name: example.name, status: "In progress", votes: 2 }]);
  await moderate(1, { status: "Declined" });
  await vote(1, true, voter, 409);
  await moderate(1, { status: "Closed" });
  assert.deepEqual((await call("/requests")).requests, []);
  const next = await submit();
  await moderate(1, { status: "Requested" }, 409);
  await moderate(next.id);
  await moderate(1);
  assert.equal(await db.prepare("SELECT COUNT(*) FROM votes").first("COUNT(*)"), 0);
});

test("merge keeps distinct votes, removes the source and cleans up its screenshot", async (t) => {
  const { mf, db, call, submit, vote, moderate } = await setup(t);
  await submit();
  await submit({ name: "Other title", store: "https://example.org/alternate" });
  await moderate(2, { mergeInto: 1 }, 409);
  await moderate(1, { status: "Planned" });
  await moderate(2, { status: "Requested" });
  await vote(2, true, crypto.randomUUID());
  await db.prepare("INSERT INTO screenshots VALUES ('key', 'YQ==')").run();
  await db.prepare("UPDATE requests SET screenshot = 'd1:key' WHERE id = 2").run();
  const preview = await mf.dispatchFetch(api + "/admin/requests/2/screenshot", { headers: { authorization } });
  assert.equal(preview.headers.get("Content-Type"), "image/jpeg");
  assert.equal(await preview.text(), "a");
  assert.equal((await call("/requests")).requests[0].id, 2);
  await moderate(2, { mergeInto: 2 }, 400);
  await moderate(2, { mergeInto: 1 });
  await call("/admin/requests/2/screenshot", { headers: { authorization } }, 404);
  assert.deepEqual((await call("/requests")).requests, [{ id: 1, name: example.name, votes: 2, status: "Planned" }]);
  assert.equal(await db.prepare("SELECT key FROM screenshots").first(), null);
  await moderate(2, undefined, 404);
});

test("origin checks protect admin data and allow the collection's preflight", async (t) => {
  const { mf, call } = await setup(t);
  const response = await mf.dispatchFetch(api + "/requests/1/vote", { method: "OPTIONS", headers: { origin: site } });
  assert.equal(response.status, 204);
  assert.equal(response.headers.get("Access-Control-Allow-Origin"), site);
  await call("/requests", { headers: { origin: "https://other.example" } }, 403);
  await call("/admin/requests", { headers: { origin: site, authorization } }, 403);
  await call("/admin/requests", { headers: { authorization: "Bearer " + crypto.randomUUID() } }, 401);
  await call("/admin/requests/1/screenshot", {}, 401);
  await call("/requests/1/vote", { method: "POST", body: "not JSON" }, 415);
  await call("/requests/1/vote", {
    method: "POST", headers: { "Content-Type": "application/json" }, body: "x".repeat(8193),
  }, 413);
});

test("invalid store links, invalid challenges and the hourly submission limit", async (t) => {
  const { submit } = await setup(t);
  for (const store of ["bad", "http://example.org", "https://user@example.org", "https://store.steampowered.com/"]) {
    await submit({ store }, 400);
  }
  for (const token of ["invalid", "elsewhere", "vote"]) await submit({ token }, 403);
  await submit();
  for (let index = 0; index < 4; index++) await submit({}, 409);
  await submit({}, 429);
});
