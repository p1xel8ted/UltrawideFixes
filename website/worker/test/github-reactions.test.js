import assert from "node:assert/strict";
import { test } from "node:test";
import { hash } from "../src/account.js";
import { releaseReactions } from "../src/github-reactions.js";

const endpoint = "https://api.github.com/repos/p1xel8ted/UltrawideFixes/releases/987/reactions";
const session = { login: "player", token: crypto.randomUUID(), voter: await hash("github/42") };
const page = "BeautifulMysticSurvivors";
const other = "SexyMysticSurvivors";
const games = { [page]: 987, [other]: 987 };
const me = { id: 42, login: "player-renamed" };
const someoneElse = { id: 17, login: "player" };

function setup(t, respond, manifest = games) {
  const origin = "https://" + crypto.randomUUID() + ".example";
  t.mock.method(globalThis, "fetch", async (url, options) => {
    assert.equal(options.redirect, "manual");
    if (String(url) === origin + "/UltrawideFixes/reaction-releases.json") {
      assert.equal(options.headers, undefined);
      return Response.json(manifest);
    }
    assert.equal(options.headers.Authorization, "Bearer " + session.token);
    return respond(url, options);
  });
  return (change = null, game = page) => releaseReactions(origin, game, session, change);
}

test("reads all pages, matches the stable GitHub user ID, and removes only that user's own reaction", async t => {
  const writes = [];
  const call = setup(t, (url, { method }) => {
    if (method === "DELETE") {
      writes.push(url);
      return new Response(null, { status: 204 });
    }
    assert.equal(method, "GET");
    const remote = { id: 123, content: "heart", user: someoneElse };
    if (url === endpoint + "?per_page=100&page=1") {
      return Response.json([remote, { id: 66, content: "eyes", user: null }], {
        headers: { Link: `<${endpoint}?page=2>; rel="next"` },
      });
    }
    assert.equal(url, endpoint + "?per_page=100&page=2");
    return Response.json([remote, { id: 456, content: "heart", user: me }]);
  });
  assert.deepEqual(await call(), { counts: { eyes: 1, heart: 2 }, selected: ["heart"] });
  assert.deepEqual(await call({ reaction: "heart", active: true }), { counts: { eyes: 1, heart: 2 }, selected: ["heart"] });
  assert.deepEqual(await call({ reaction: "heart", active: false }, other), { counts: { eyes: 1, heart: 1 }, selected: [] });
  assert.deepEqual(writes, [endpoint + "/456"]);
});

test("add and remove taps are idempotent and use only the shared GitHub release", async t => {
  const reactions = [{ id: 112, content: "+1", user: someoneElse }];
  const writes = [];
  const call = setup(t, (url, { method, body }) => {
    if (method === "GET") return Response.json(reactions);
    writes.push([method, url]);
    if (method === "POST") {
      assert.deepEqual(JSON.parse(body), { content: "rocket" });
      reactions.push({ id: 222, content: "rocket", user: me });
      return Response.json(reactions.at(-1), { status: 201 });
    }
    reactions.pop();
    return new Response(null, { status: 204 });
  });
  const add = { reaction: "rocket", active: true };
  const expected = { counts: { "+1": 1, rocket: 1 }, selected: ["rocket"] };
  assert.deepEqual(await call(add), expected);
  assert.deepEqual(await call(add, other), expected);
  assert.deepEqual(await call({ reaction: "+1", active: false }), expected);
  for (let i = 0; i < 2; i++) {
    assert.deepEqual(await call({ reaction: "rocket", active: false }), { counts: { "+1": 1 }, selected: [] });
  }
  assert.deepEqual(writes, [["POST", endpoint], ["DELETE", endpoint + "/222"]]);
});

test("invalid choices, unknown game pages and malformed manifests never reach GitHub", async t => {
  let calls = 0;
  const call = setup(t, () => calls++);
  await assert.rejects(call({ reaction: "eyes", active: true }), { status: 400 });
  await assert.rejects(call({ reaction: "heart", active: "yes" }), { status: 400 });
  await assert.rejects(call(null, "missing"), { status: 404 });
  await assert.rejects(call(null, "toString"), { status: 404 });
  await assert.rejects(call(null, "bad/page"), { status: 400 });
  const broken = setup(t, () => calls++, { [page]: "invalid" });
  await assert.rejects(broken(), { status: 503 });
  assert.equal(calls, 0);
});

test("expired GitHub access, throttling and write errors surface without exposing upstream details", async t => {
  let status = 401;
  const call = setup(t, (_, { method }) => {
    if (method === "GET" && status === 422) return Response.json([]);
    return Response.json({ message: "private error" }, { status });
  });
  await assert.rejects(call(), { status: 401, message: /sign in with GitHub again/ });
  status = 429;
  await assert.rejects(call(), { status: 429 });
  status = 422;
  await assert.rejects(call({ reaction: "heart", active: true }), { status: 502, message: /^GitHub reactions/ });
});
