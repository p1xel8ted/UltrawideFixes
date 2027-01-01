import assert from "node:assert/strict";
import { readFileSync, readdirSync } from "node:fs";
import { test } from "node:test";
import { Miniflare, convertV4MiniflareOptions, FormData, Response } from "miniflare";
import { unstable_splitSqlQuery } from "wrangler";

const api = "https://requests.example";
const site = "https://collection.example";
const webhook = "https://discord.com/api/webhooks/123456789012345678/" + "test-only_".repeat(7);
const moderator = crypto.randomUUID();
const authorization = "Bearer " + moderator;
const syncToken = crypto.randomUUID();
const syncAuth = "Bearer " + syncToken;
const voter = crypto.randomUUID();
const signInConfig = {
  clientId: "test-app", clientSecret: crypto.randomUUID(), encryptionKey: crypto.getRandomValues(Buffer.alloc(32)).toString("base64"),
};
const loginSettings = { GITHUB_LOGIN: JSON.stringify(signInConfig) };
const grant = { code: "test-code", verifier: "a".repeat(64) };
const migrations = new URL("../migrations/", import.meta.url);
const migration = readdirSync(migrations).filter(file => file.endsWith(".sql")).sort()
  .map(file => readFileSync(new URL(file, migrations), "utf8")).join("\n");
const example = {
  name: "A Game", store: "https://store.steampowered.com/app/42/", resolution: "3440 × 1440",
  antiCheat: "No", problem: "Zoomed in.", token: "request", voter,
};

async function setup(t, discordStatus, bindings = {}) {
  const messages = [];
  const challenges = [];
  const outbound = [];
  const github = { id: 54, login: "example", token: crypto.randomUUID(), lifetime: 7200, calls: 0 };
  const pages = { calls: 0, ids: ["LiveALive", "BeautifulMysticSurvivors", "SexyMysticSurvivors"] };
  const mods = { calls: 0, rows: [
    { domain: "graveyardkeeper", id: 41 },
    { domain: "sunhaven", id: 41 },
    { domain: "vampiresurvivors", id: 79, ultrawidePage: "VampireSurvivors" },
  ] };
  const steam = { calls: [], games: [{ appid: 42, name: "A different title", playtime_forever: 123 }] };
  const mf = new Miniflare(convertV4MiniflareOptions({
    name: "test-requests",
    modules: ["src/worker.js", "src/screenshots.js", "src/discord.js", "src/library.js",
      "src/account.js", "src/github-reactions.js", "src/maintenance.js", "src/dependencies.js",
      "src/collections.js", "src/personal.js"]
      .map(path => ({ type: "ESModule", path })),
    compatibilityDate: "2026-11-01",
    d1Databases: ["DB"],
    bindings: {
      SITE_ORIGIN: site, TURNSTILE_SECRET: crypto.randomUUID(), ADMIN_TOKEN: moderator,
      ...(discordStatus && { DISCORD_WEBHOOK_URL: webhook }),
      ...bindings,
    },
    async outboundService(request) {
      outbound.push(request.url);
      if (request.url === "https://github.com/login/oauth/access_token") {
        github.calls++;
        assert.equal(request.method, "POST");
        const form = new URLSearchParams(await request.text());
        assert.equal(form.get("client_id"), signInConfig.clientId);
        assert.equal(form.get("client_secret"), signInConfig.clientSecret);
        if (form.get("grant_type") === "refresh_token") {
          assert.equal(form.get("refresh_token"), github.refresh);
          if (github.revoked) return Response.json({error:"bad_refresh_token"});
          github.token = crypto.randomUUID();
          github.refresh = crypto.randomUUID();
          return Response.json({access_token:github.token, refresh_token:github.refresh, expires_in:28800});
        }
        assert.equal(form.get("redirect_uri"), site + "/");
        if (form.get("code") !== grant.code || form.get("code_verifier") !== grant.verifier) {
          return Response.json({ error: "bad_verification_code" });
        }
        return Response.json({ access_token: github.token, expires_in: github.lifetime, refresh_token: github.refresh });
      }
      if (request.url === "https://api.github.com/user") {
        assert.equal(request.headers.get("Authorization"), "Bearer " + github.token);
        return Response.json({ login: github.login, id: github.id, email: "private@example.org" });
      }
      if (request.url === site + "/UltrawideFixes/download-counts.json") {
        assert.equal(request.headers.has("Authorization"), false);
        return Response.json({Game:[3456,true], "mod:game/1":[88,false]});
      }
      if (request.url === site + "/UltrawideFixes/steam-history.json") {
        assert.equal(request.headers.has("Authorization"), false);
        return Response.json({"123":{builds:[[1700000000, 765]]}});
      }
      if (request.url === site + "/UltrawideFixes/project-registry.json") {
        assert.equal(request.headers.has("Authorization"), false);
        return Response.json({ schemaVersion: 1, projects: {
          ...pages.projects,
          "fix:Game": {name:"Game", steam:"123", kind:"fix", status:"listed", pages:["Game", "mod:game/1"]},
        }, pages: {
          ...pages.listings,
          Game: {project:"fix:Game",name:"Game",updated:"2026-01-01T10:00:00Z",url:site, packages:[{id:pages.asset || 42, version:"1.0", name:"test.zip"}]},
          "mod:game/1": {project:"fix:Game",name:"Fix",updated:"2026-02-01T10:00:00Z",nexus:"https://www.nexusmods.com/game/mods/1", url:site, version:"1.0"},
        }});
      }
      if (request.url === site + "/UltrawideFixes/reaction-releases.json") {
        assert.equal(request.headers.has("Authorization"), false);
        return Response.json({ LiveALive: 123 });
      }
      if (request.url === "https://api.github.com/repos/p1xel8ted/UltrawideFixes/releases/123/reactions?per_page=100&page=1") {
        assert.equal(request.headers.get("Authorization"), "Bearer " + github.token);
        return Response.json([{ id: 17, content: "heart", user: { id: github.id } }]);
      }
      if (request.url === site + "/UltrawideFixes/reaction-pages.json") {
        pages.calls++;
        return Response.json(pages.ids, { status: pages.status ?? 200 });
      }
      if (request.url === site + "/UltrawideFixes/mods.json") {
        mods.calls++;
        assert.equal(request.headers.has("Authorization"), false);
        return Response.json(mods.rows, { status: mods.status ?? 200 });
      }
      if (new URL(request.url).hostname === "api.steampowered.com") {
        steam.calls.push(request);
        return Response.json({ response: { game_count: steam.count ?? steam.games.length, games: steam.games } },
          { status: steam.status ?? 200 });
      }
      if (new URL(request.url).hostname === "discord.com") {
        const id = String(500000000000000000n + BigInt(messages.length));
        messages.push({ id, url: request.url, method: request.method, body: await request.json(),
          auth: request.headers.get("Authorization") });
        return Response.json({ id }, { status: discordStatus });
      }
      assert.equal(request.url, "https://challenges.cloudflare.com/turnstile/v0/siteverify");
      const token = new URLSearchParams(await request.text()).get("response");
      challenges.push(token);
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
  function submit(data = {}, status = 201, headers = {}) {
    const body = new FormData();
    for (const [name, value] of Object.entries({ ...example, ...data })) {
      if (value !== undefined) body.set(name, value);
    }
    return call("/requests", { method: "POST", headers: { origin: site, ...headers }, body }, status);
  }
  function vote(id, voted, user = voter, status = 200, headers = {}) {
    return call(`/requests/${id}/vote`, {
      method: "POST", headers: { "Content-Type": "application/json", origin: site, ...headers },
      body: JSON.stringify({ voted, voter: user, token: "vote" }),
    }, status);
  }
  function react(page, changes = {}, status = 200) {
    return call("/reactions/" + page, {
      method: "POST", headers: { "Content-Type": "application/json", origin: site },
      body: JSON.stringify({ voter, reaction: "+1", active: true, ...changes }),
    }, status);
  }
  function moderate(id, data, status = 200) {
    return call(`/admin/requests/${id}`, {
      method: data ? "PATCH" : "DELETE", headers: { authorization, "Content-Type": "application/json" },
      body: JSON.stringify(data),
    }, status);
  }
  function sync(games, status = 200, headers = {}) {
    return call("/admin/library", {
      method: "PUT", headers: { "Content-Type": "application/json", authorization: syncAuth, ...headers },
      body: JSON.stringify({ games }),
    }, status);
  }
  const syncSteam = (status = 200, auth = authorization) =>
    call("/admin/library/steam", { method: "POST", headers: { authorization: auth } }, status);
  function account(path = "", headers = {}, data, status = 200) {
    return call("/account" + path, {
      method: data ? "POST" : "GET", headers: { "Content-Type": "application/json", origin: site, ...headers },
      body: JSON.stringify(data),
    }, status);
  }
  return { mf, db, call, submit, vote, moderate, messages, sync, steam, syncSteam, react,
    pages, mods, challenges, github, account, outbound };
}

const bearer = ({ token }) => ({ authorization: "Bearer " + token });

test("whole-game follows include all listings, keep direct follows and share read state", async t => {
  const {account,pages,db} = await setup(t,null,loginSettings);
  pages.ids.push("Game");
  const auth = bearer(await account("/login",{},grant));
  const get = async () => (await account("/feed",auth)).items;
  const follow = {hub:"123",active:true};
  await account("/game",{},follow,401);
  await account("/game",auth,{hub:"missing",active:true},404);
  await account("/game",auth,follow);
  assert.deepEqual((await account("",auth)).account.games,{"123":"Game"});
  assert.ok((await get()).every(i => i.following && !i.unread));
  await db.prepare("UPDATE game_follows SET added=1").run();
  const items = await get();
  assert.equal(items.length,2);
  assert.ok(items.every(i => i.unread));
  await account("/feed/read",auth,{items:items.map(({page,at}) => ({page,at}))});
  assert.ok((await get()).every(i => !i.unread));
  await account("/follow",auth,{page:"Game",active:true,updated:"2025-01-01T00:00:00Z"});
  assert.equal((await get()).length,2);
  await account("/game",auth,{...follow,active:false});
  assert.deepEqual((await get()).map(i => [i.page,i.unread]),[["Game",false]]);
});

test("account feed deduplicates saves and follows, isolates reads and excludes old or private feedback", async t => {
  const {account,github,pages,mods,db} = await setup(t,null,loginSettings);
  pages.ids.push("Game");
  mods.rows.push({domain:"game",id:1});
  const auth = bearer(await account("/login",{},grant));
  const get = async () => (await account("/feed",auth)).items;
  await account("/feed",{},undefined,401);
  assert.deepEqual(await get(),[]);
  const active = {page:"Game",active:true};
  await account("/save",auth,active);
  assert.equal((await get())[0].unread,false);
  await account("/follow",auth,{...active,updated:"2025-01-01T00:00:00Z"});
  await account("/save",auth,{page:"mod:game/1",active:true});
  const items = await get();
  assert.equal(items.length,2);
  assert.equal(items[0].page,"mod:game/1");
  assert.ok(items[1].unread && items[1].saved && items[1].following);
  const read = at => account("/feed/read",auth,{items:[{page:"Game",at}]});
  await read(items[1].at);
  await read(1);
  assert.equal((await get())[1].unread,false);
  await account("/feed/read",auth,{items:[{page:"Game",at:Date.now()+86400000}]},400);
  github.id++;
  const other = bearer(await account("/login",{},grant));
  assert.deepEqual((await account("/feed",other)).items,[]);
  await account("/compatibility/Game",other,{version:"1.0",build:"765",status:"partial",note:"private info"});
  const [alert] = await get();
  assert.equal(alert.page,"Game");
  assert.equal(alert.totals.partial,1);
  assert.equal(alert.unread,true);
  assert.ok(!JSON.stringify(alert).includes("private info"));
  await db.prepare("UPDATE compatibility SET build='old'").run();
  assert.equal((await get())[1].warning,0);
  await account("/save",auth,{page:"Game",active:false});
  assert.equal((await get()).length,2);
  await account("/follow",auth,{page:"Game",active:false});
  assert.equal((await get()).length,1);
  assert.equal(await db.prepare("SELECT count(*) AS n FROM feed_reads").first("n"),0);
});

test("compatibility is per account, listing, version and build, with private notes", async t => {
  const { account, github, call, db } = await setup(t, null, loginSettings);
  const first = bearer(await account("/login", {}, grant));
  const path = "/compatibility/mod:game/1";
  const data = {version:"1.0",build:"765",status:"partial",note:"private text"};
  await account(path, {}, data, 401);
  await account(path, first, {...data,build:"old"}, 409);
  await account(path, first, {...data,version:"old"}, 409);
  await account(path, first, {...data,status:"fake"}, 400);
  await account(path, first, {...data,note:"a".repeat(501)}, 400);
  await account("/compatibility/Unknown", first, data, 404);
  await account(path, first, data);
  await account(path, first, data);
  assert.deepEqual((await account(path, first)).mine, {status:"partial",note:data.note});
  assert.deepEqual(await call(path), {version:"1.0",build:"765",totals:{partial:1}});
  assert.deepEqual((await call("/compatibility/Game")).totals, {});
  await account("/manage/feedback/mod:game/1",first,undefined,403);
  github.id = 10510767;
  const owner = bearer(await account("/login", {}, grant));
  assert.equal((await account(path, owner)).mine, undefined);
  await account("/manage/trends",first,undefined,403);
  const search = (data,status=200,extra={})=>call("/search-count",{method:"POST",
    headers:{origin:site,"content-type":"application/json",...extra},body:JSON.stringify(data)},status);
  await search({language:"en",empty:true,query:"private"},400);
  await search({language:"xx",empty:true},400);
  await search({language:"en",empty:true},403,{cookie:"session=value"});
  await search({language:"en",empty:true});
  await search({language:"en",empty:false});
  await db.prepare("INSERT INTO search_counts VALUES(unixepoch()/86400-10,'en',1,1)").run();
  const digest = await account("/manage/trends",owner);
  assert.deepEqual(digest[0].searches,{en:{searches:2,empty:1}});
  assert.deepEqual(digest[1].searches,{en:{searches:3,empty:2}});
  assert.equal(digest.length,2);
  assert.equal(digest[0].pages.find(item=>item.page==="mod:game/1").reports,1);
  assert.equal(digest[0].start,undefined);
  assert.doesNotMatch(JSON.stringify(digest),/private text|note|voter/);
  await account("/manage/trends",owner);
  assert.equal(await db.prepare("SELECT COUNT(*) AS n FROM daily_metrics").first("n"),1);
  assert.equal((await account("/manage/feedback/mod:game/1",owner))[0].note, data.note);
  await account(path, owner, {...data,status:"working"});
  assert.deepEqual((await call(path)).totals,{partial:1,working:1});
  const index = await call("/compatibility",{headers:{origin:"https://reader.example"}});
  assert.deepEqual(index.pages["mod:game/1"],{version:"1.0",build:"765",totals:{working:1,partial:1,broken:0}});
  assert.doesNotMatch(JSON.stringify(index),/private text|voter|note|login/);
  await call("/account/compatibility/mod:game/1",{headers:{origin:"https://reader.example"}},403);
  await account(path,first,{...data,status:"broken"});
  assert.deepEqual((await call(path)).totals,{broken:1,working:1});
  const brokenCount = async () => (await account("/manage/maintenance",owner))
    .find(row=>row.page==="mod:game/1").feedback.find(item=>item.status==="broken").recent;
  assert.equal(await brokenCount(),1);
  await db.prepare("UPDATE compatibility SET updated=unixepoch()-604801 WHERE status='broken'").run();
  assert.equal(await brokenCount(),0);
  await account(path,first,{...data,status:"remove"});
  assert.deepEqual(await account("/manage/feedback/mod:game/1",owner),[]);
  await db.prepare("UPDATE compatibility SET build='1'").run();
  assert.deepEqual((await call("/compatibility")).pages["mod:game/1"].totals,{working:0,partial:0,broken:0});
  assert.deepEqual((await call(path)).totals,{});
  const row = (await account("/manage/maintenance",owner)).find(r => r.page==="mod:game/1");
  assert.equal(row.feedback[0].current,false);
});

test("display settings follow the GitHub identity and only seed an empty account", async t => {
  const { account, github } = await setup(t, null, loginSettings);
  const first = bearer(await account("/login", {}, grant));
  const display = { language:"ja", size:150, motion:true, contrast:false, underline:true };
  const data = { login:github.login, display, initial:true };
  await account("/preferences", {}, data, 401);
  await account("/preferences", first, {...data, login:"other"}, 409);
  for (const bad of [{size:500}, {language:"xx"}, {motion:1}, {extra:0}]) {
    await account("/preferences", first, {...data, display:{...display,...bad}}, 400);
  }
  await account("/preferences", first, data);
  const reset = { language:"auto", size:100, motion:false, contrast:false, underline:false };
  assert.deepEqual((await account("/preferences", first, {...data, display:reset})).display, display);
  github.login = "renamed";
  const second = await account("/login", {}, grant);
  assert.deepEqual(second.account.display, display);
  await account("/preferences", bearer(second), {login:github.login, display:reset, initial:false});
  assert.deepEqual((await account("", first)).account.display, reset);
  github.id++;
  assert.equal((await account("/login", {}, grant)).account.display, undefined);
});

test("release reactions rotate encrypted credentials once without extending site access", async t => {
  const { account, mf, db, github } = await setup(t, null, loginSettings);
  github.refresh = crypto.randomUUID();
  const response = await mf.dispatchFetch(api + "/account/login", {
    method:"POST", headers:{origin:site, "Content-Type":"application/json"},
    body:JSON.stringify({...grant, rememberSite:true}),
  });
  const auth = {cookie:response.headers.get("set-cookie").split(";")[0], authorization:"Session"};
  assert.ok(!(await response.text()).includes(github.refresh));
  const expiry = await db.prepare("SELECT expires FROM site_sessions").first("expires");
  await db.prepare("DELETE FROM account_sessions").run();
  const react = () => account("/reactions/LiveALive",auth);
  for (let round = 1; round <= 2; round++) {
    const before = github.refresh;
    await db.prepare("UPDATE site_sessions SET github_expires=0").run();
    await Promise.all([react(), react()]);
    assert.equal(github.calls, 1 + round);
    assert.notEqual(github.refresh, before);
    const row = await db.prepare("SELECT * FROM site_sessions").first();
    assert.equal(row.expires,expiry);
    assert.ok(!Buffer.from(row.github).includes(github.refresh));
    assert.ok(!Buffer.from(row.github).includes(github.token));
  }
  github.revoked = true;
  await db.prepare("UPDATE site_sessions SET github_expires=0").run();
  await account("/reactions/LiveALive",auth,undefined,428);
  await account("/reactions/LiveALive",auth,undefined,428);
  assert.equal(github.calls,4);
  await account("",auth);
  await account("/logout",auth,{});
  assert.equal(await db.prepare("SELECT count(*) AS n FROM site_sessions").first("n"),0);
});

test("site login keeps local features for 30 days without extending GitHub access", async t => {
  const { account, mf, db, submit, moderate, vote } = await setup(t, null, loginSettings);
  const login = () => mf.dispatchFetch(api + "/account/login", {
    method: "POST", headers: { origin: site, "Content-Type": "application/json" },
    body: JSON.stringify({...grant, rememberSite:true}),
  });
  const response = await login();
  const value = response.headers.get("set-cookie");
  assert.match(value, /^__Host-uwf-site=[a-f0-9]{64}; Path=\/; Secure; HttpOnly; SameSite=None; Partitioned; Max-Age=2592000$/);
  const auth = {cookie:value.split(";")[0], authorization:"Session"};
  const remaining = await db.prepare("SELECT expires-unixepoch() AS remaining FROM site_sessions").first("remaining");
  assert.ok(remaining > 2591900 && remaining <= 2592000);
  await account("/manage/maintenance",auth,undefined,403);
  await account("",{...auth,origin:"https://other.example"},undefined,403);
  await account("",{authorization:"Session"},undefined,401);
  await account("/reactions/LiveALive",auth);
  await db.prepare("UPDATE account_sessions SET expires=0").run();
  await db.prepare("UPDATE site_sessions SET github_expires=0").run();
  await account("/reactions/LiveALive",auth,undefined,428);
  const page = "mod:graveyardkeeper/41";
  const updated = "2026-12-31T01:22:33Z";
  await account("/save",auth,{page, active:true});
  await account("/follow",auth,{page, active:true, updated});
  await account("/reactions/"+page,auth,{reaction:"heart",active:true});
  const {id} = await submit({},201,auth);
  await moderate(id,{status:"Requested"});
  await vote(id,true,crypto.randomUUID(),200,auth);
  const restored = (await account("",auth)).account;
  assert.deepEqual(restored.saved,[page]);
  assert.deepEqual(restored.following,{[page]:updated});
  assert.deepEqual(restored.votes,[id]);
  await db.prepare("UPDATE site_sessions SET expires=0").run();
  await account("",auth,undefined,401);
  await db.prepare("UPDATE site_sessions SET expires=unixepoch()+60").run();
  await account("/logout",auth,{});
  await account("",auth,undefined,401);
});

test("remembered management survives account expiry but cannot act as a GitHub session", async t => {
  const { account, github, mf, db } = await setup(t, null, loginSettings);
  const login = () => mf.dispatchFetch(api + "/account/login", {
    method: "POST", headers: { origin: site, "Content-Type": "application/json" },
    body: JSON.stringify({...grant, rememberDashboard:true}),
  });
  const guest = await login();
  assert.match(guest.headers.get("set-cookie"), /Max-Age=0/);
  github.id = 10510767;
  const response = await login();
  assert.equal(response.headers.get("access-control-allow-credentials"), "true");
  const value = response.headers.get("set-cookie");
  assert.match(value, /^__Host-uwf-owner=[a-f0-9]{64}; Path=\/; Secure; HttpOnly; SameSite=None; Partitioned; Max-Age=2592000$/);
  const auth = {cookie: value.split(";")[0]};
  const result = await response.json();
  assert.ok(!value.includes(result.token));
  await db.prepare("DELETE FROM account_sessions").run();
  assert.deepEqual(await account("/manage/session",auth),{remembered:true});
  await account("/manage/maintenance",auth);
  await account("/manage/maintenance",{...auth, origin:"https://other.example"},undefined,403);
  await account("",auth,undefined,401);
  await account("/reactions/Example",auth,undefined,401);
  await db.prepare("UPDATE owner_sessions SET expires=0").run();
  await account("/manage/maintenance",auth,undefined,401);
  await db.prepare("UPDATE owner_sessions SET expires=unixepoch()+60").run();
  await account("/logout",auth,{});
  await account("/manage/maintenance",auth,undefined,401);
});

test("management uses the verified GitHub owner ID, not the login or a client claim", async t => {
  const {account, github, call, pages, mf, db} = await setup(t, null, {...loginSettings, BUG_SYNC_TOKEN: syncToken});
  github.login = "p1xel8ted";
  const ordinary = await account("/login", {}, {...grant, manager:true, id:10510767});
  assert.equal(ordinary.account.manager, undefined);
  const guest = {authorization:"Bearer " + ordinary.token};
  for (const route of ["maintenance","requests","library","bugs","issues","roadmap"]) {
    await account("/manage/" + route, guest, undefined, 403);
    await account("/manage/" + route, {}, undefined, 401);
  }
  await account("/manage/maintenance", guest, {manager:true}, 403);
  github.id = 10510767;
  github.login = "renamed";
  const owner = await account("/login", {}, grant);
  assert.equal(owner.account.manager, true);
  const auth = {authorization:"Bearer " + owner.token};
  assert.equal((await account("", auth)).account.manager, true);
  await account("/manage/maintenance", {...auth,origin:"https://other.example"}, undefined, 403);
  await call("/admin/maintenance",{headers:auth},401);
  await call("/admin/roadmap",{headers:{authorization}},403);
  await db.prepare("INSERT INTO roadmap(section,topic,task) VALUES('Group','Topic','Test')").run();
  const task = {id:1,done:true,revision:0};
  await account("/manage/roadmap",guest,task,403);
  await account("/manage/roadmap",auth,{...task,done:"yes"},400);
  await account("/manage/roadmap",auth,task);
  await account("/manage/roadmap",auth,{...task,done:false},409);
  assert.equal((await account("/manage/roadmap",auth))[0].done,1);
  await account("/manage/roadmap",auth,{...task,revision:1,done:false});
  assert.equal((await account("/manage/roadmap",auth))[0].done,0);
  await call("/account/manage/library",{method:"PUT",headers:{...auth,origin:site}},403);
  await account("/manage/requests",auth);
  await account("/manage/library",auth);
  const upload = (data, status, token = syncAuth) => call("/admin/bugs", {method:"PUT",
    headers:{authorization:token,"Content-Type":"application/json"}, body:JSON.stringify(data)}, status);
  const counts = {"abc/1":{new:1, private:1, fixed:4}};
  await upload(counts,401,authorization);
  await upload({"abc/1":{description:"no"}},400);
  await upload(counts,200);
  await call("/admin/bugs",{headers:{authorization:syncAuth}},401);
  assert.deepEqual((await account("/manage/bugs",auth)).counts,counts);
  const item = {id:"n:77",title:"Test",page:"mod:game/1",github:"Game-Mods#2",state:"closed",
    status:"new",nexus:"77",similar:[],updated:"2026-12-01T00:00:00Z"};
  const send = (row,status,token=syncAuth) => call("/admin/issues",{method:"PUT",
    headers:{authorization:token,"Content-Type":"application/json"},body:JSON.stringify({items:[row]})},status);
  await send(item,401,authorization);
  await send({...item,body:"private"},400);
  await send({...item,github:"https://example.org"},400);
  await send(item,200);
  await call("/admin/issues",{headers:{authorization:syncAuth}},401);
  const review = {id:item.id,revision:"abc"};
  await account("/manage/issues/review",guest,review,403);
  await account("/manage/issues/review",auth,review);
  const inbox = await account("/manage/issues",auth);
  assert.deepEqual(inbox.items,[item]);
  assert.equal(inbox.reviews[item.id],"abc");
  await account("/manage/issues/review",auth,{...review,revision:""});
  assert.deepEqual((await account("/manage/issues",auth)).reviews,{});
  const preflight = await mf.dispatchFetch(api + "/account/manage/requests/1", {method:"OPTIONS", headers:{origin:site}});
  assert.match(preflight.headers.get("Access-Control-Allow-Methods"), /PATCH, DELETE/);
  const rows = await account("/manage/maintenance",auth);
  assert.equal(rows.length,2);
  assert.equal(rows[0].queue,"Unknown");
  assert.equal(rows[0].downloads,3456);
  assert.equal(rows[0].approximate,true);
  assert.equal(rows[1].downloads,88);
  assert.deepEqual(rows, await call("/admin/maintenance",{headers:{authorization}}));
  await account("/manage/maintenance",auth,{},405);
  const route = "/manage/maintenance/verify";
  const check = {page:"Game",released:rows[0].updated,...rows[0].current};
  await account(route,guest,check,403);
  await account(route,auth,{...check,build:"old"},409);
  await account(route,auth,{...check,released:"old"},409);
  await account(route,auth,{...check,page:"missing"},404);
  await account(route,auth,check);
  const [verified,other] = await account("/manage/maintenance",auth);
  assert.equal(verified.verified.build,"765");
  assert.equal(verified.age,0);
  assert.equal(other.verified,undefined);
  await account(route,auth,{page:"Game",undo:1},409);
  await account(route,auth,{page:"Game",undo:verified.verified.checked});
  assert.equal((await account("/manage/maintenance",auth))[0].verified,undefined);
  assert.equal((await call("/compatibility/Game")).checks,undefined);
  await account(route,auth,{...check,publishPlatform:"private note"},400);
  await account(route,guest,{...check,publishPlatform:"Windows"},403);
  await account(route,auth,{...check,publishPlatform:"Windows"});
  const [entry] = (await call("/compatibility/Game")).checks;
  assert.deepEqual(entry,{date:new Date().toISOString().slice(0,10),version:check.version,platform:"Windows"});
  const saved = (await account("/manage/maintenance",auth))[0].verified;
  await account(route,auth,{page:"Game",undo:saved.checked});
  assert.equal((await call("/compatibility/Game")).checks,undefined);
  await account("/logout",auth,{});
  await account("/manage/maintenance",auth,undefined,401);
});

test("GitHub sign-in returns only a temporary site session and the visitor's own account", async (t) => {
  const { account, db, github, mf } = await setup(t, null, loginSettings);
  await account("/login", { origin: "https://other.example" }, grant, 403);
  await account("/login", {}, { code: "a", verifier: "short" }, 400);
  assert.equal(github.calls, 0);
  await account("/login", {}, { ...grant, code: "unknown" }, 401);
  await account("/login", {}, { ...grant, verifier: "b".repeat(64) }, 401);
  const result = await account("/login", {}, grant);
  const auth = bearer(result);
  assert.deepEqual(result.account, { login: "example", saved: [], following: {}, votes: [], requests: [] });
  assert.match(result.token, /^[a-f0-9]{64}$/);
  assert.equal(JSON.stringify(result).includes(github.token), false);
  assert.deepEqual(await account("", auth), { account: result.account });
  const session = await db.prepare("SELECT *, expires - unixepoch() AS remaining FROM account_sessions").first();
  assert.notEqual(session.digest, result.token);
  assert.equal(Buffer.from(session.github).includes(github.token), false);
  assert.ok(session.remaining <= github.lifetime && session.remaining > github.lifetime - 10);
  await account("", {}, undefined, 401);
  await account("", { ...auth, origin: "https://other.example" }, undefined, 403);
  for (const path of ["/account", "/account/save", "/requests", "/requests/45/vote"]) {
    const options = await mf.dispatchFetch(api + path, { method: "OPTIONS", headers: { origin: site } });
    assert.match(options.headers.get("Access-Control-Allow-Headers"), /Authorization/);
  }
  await account("/logout", auth, {});
  await account("", auth, undefined, 401);
  assert.equal(await db.prepare("SELECT COUNT(*) AS n FROM account_sessions").first("n"), 0);
  github.lifetime = 86400;
  const later = bearer(await account("/login", {}, grant));
  assert.ok(await db.prepare("SELECT expires - unixepoch() AS n FROM account_sessions").first("n") <= 28800);
  await db.prepare("UPDATE account_sessions SET expires = 0").run();
  await account("", later, undefined, 401);
});

test("GitHub sign-in is optional when the Worker has no app settings", async (t) => {
  const { account, github, submit } = await setup(t);
  await account("/login", {}, grant, 503);
  assert.equal(github.calls, 0);
  assert.equal((await submit()).status, "Pending");
});

test("signed-in reactions use the server-side GitHub session until sign-out", async (t) => {
  const { account } = await setup(t, null, loginSettings);
  const auth = bearer(await account("/login", {}, grant));
  const path = "/reactions/LiveALive";
  assert.deepEqual(await account(path, auth), { counts: { heart: 1 }, selected: ["heart"] });
  await account("/logout", auth, {});
  await account(path, auth, undefined, 401);
});

test("account saves and follows sync across devices and renames while other users stay separate", async (t) => {
  const { account, github } = await setup(t, null, loginSettings);
  const first = bearer(await account("/login", {}, grant));
  const page = "LiveALive";
  const updated = "2026-12-31T01:22:33Z";
  const active = { page, active: true };
  await account("/save", first, { ...active, page: "NotListed" }, 404);
  await account("/save", first, { ...active, active: 1 }, 400);
  await account("/follow", first, { ...active, updated: "2026-02-30T00:00:00Z" }, 400);
  for (let i = 0; i < 2; i++) await account("/save", first, active);
  await account("/follow", first, { ...active, updated });
  github.login = "renamed";
  const second = await account("/login", {}, grant);
  assert.deepEqual(second.account.saved, [page]);
  assert.deepEqual(second.account.following, { [page]: updated });
  assert.equal(second.account.login, github.login);
  github.id++;
  const unrelated = await account("/login", {}, grant);
  assert.deepEqual(unrelated.account.saved, []);
  assert.deepEqual(unrelated.account.following, {});
  const next = "2027-01-01T00:00:00.001Z";
  await account("/follow", bearer(second), { ...active, updated: next });
  await account("/save", bearer(second), { page, active: false });
  assert.deepEqual((await account("", first)).account.following, { [page]: next });
  assert.deepEqual((await account("", first)).account.saved, []);
  await account("/follow", first, { page, active: false });
  assert.deepEqual((await account("", bearer(second))).account.following, {});
});

test("account saves and follows keep mods, games and matching IDs in other domains separate", async (t) => {
  const { account, mods, pages, call } = await setup(t, null, loginSettings);
  const auth = bearer(await account("/login", {}, grant));
  const page = "mod:graveyardkeeper/41";
  const updated = "2026-10-25T01:56:19Z";
  for (const id of [page, "mod:sunhaven/41", "mod:vampiresurvivors/79", "LiveALive"]) {
    await account("/save", auth, { page: id, active: true });
  }
  await account("/follow", auth, { page, active: true, updated });
  await account("/logout", auth, {});
  const second = await account("/login", {}, grant);
  assert.deepEqual(second.account.saved, ["LiveALive", page, "mod:sunhaven/41", "mod:vampiresurvivors/79"]);
  assert.deepEqual(second.account.following, { [page]: updated });
  const next = "2026-11-01T09:00:00.000Z";
  await account("/follow", bearer(second), { page, active: true, updated: next });
  await account("/save", bearer(second), { page, active: false });
  const current = (await account("", bearer(second))).account;
  assert.deepEqual(current.saved, ["LiveALive", "mod:sunhaven/41", "mod:vampiresurvivors/79"]);
  assert.deepEqual(current.following, { [page]: next });
  await account("/follow", bearer(second), { page, active: false });
  assert.deepEqual((await account("", bearer(second))).account.following, {});
  assert.equal(mods.calls, 1);
  assert.equal(pages.calls, 1);

  assert.deepEqual(await call("/reactions"), { games: {} });
});

test("only listed mods can be saved or followed and removal does not need the catalog", async (t) => {
  const { account, mods, pages } = await setup(t, null, loginSettings);
  const session = await account("/login", {}, grant);
  const auth = bearer(session);
  const active = { page: "mod:graveyardkeeper/41", active: true, updated: "2026-10-25T01:56:19Z" };
  for (const page of ["graveyardkeeper/41", "mod:../41", "mod:SunHaven/41", "mod:sunhaven/0",
    "mod:sunhaven/041", "mod:sunhaven/4.1", "mod:sunhaven/41/1", "mod:" + "a".repeat(128) + "/1"]) {
    await account("/save", auth, { ...active, page }, 400);
  }
  mods.status = 503;
  for (const path of ["/save", "/follow"]) {
    await account(path, auth, { page: "mod:retired/1", active: false });
  }
  assert.equal(mods.calls, 0);
  await account("/save", auth, active, 503);
  mods.status = 200;
  const valid = mods.rows;
  for (const bad of [[], [...valid, { domain: "bad/path", id: 2 }], [...valid, { domain: "game", id: "4" }]]) {
    mods.rows = bad;
    await account("/follow", auth, active, 503);
  }
  mods.rows = valid;
  await account("/save", auth, { ...active, page: "mod:sunhaven/79" }, 404);
  await account("/follow", auth, { ...active, page: "mod:unknown/41" }, 404);
  await account("/follow", auth, { ...active, updated: "2026-10-25T01:56:19" }, 400);
  assert.deepEqual((await account("", auth)).account, session.account);
  assert.equal(pages.calls, 0);
  await account("/save", auth, active);
  assert.deepEqual((await account("", auth)).account.saved, [active.page]);
});

test("account request tracking is private and votes count once across browsers", async (t) => {
  const { github, account, submit, vote, moderate, call, challenges } = await setup(t, null, loginSettings);
  const first = bearer(await account("/login", {}, grant));
  const second = bearer(await account("/login", {}, grant));
  await submit({ token: "invalid" }, 403, first);
  const { id } = await submit({}, 201, first);
  assert.deepEqual((await account("", second)).account.requests, [{ id, name: example.name, status: "Pending" }]);
  assert.deepEqual((await call("/requests")).requests, []);
  github.id++;
  const other = await account("/login", {}, grant);
  assert.deepEqual(other.account.requests, []);
  assert.deepEqual(other.account.votes, []);
  await moderate(id, { status: "Requested" });
  assert.equal((await vote(id, true, crypto.randomUUID(), 200, second)).votes, 1);
  assert.deepEqual((await account("", second)).account.votes, [id]);
  assert.deepEqual((await account("", first)).account.requests, [{ id, name: example.name, status: "Requested" }]);
  assert.equal((await vote(id, false, crypto.randomUUID(), 200, first)).votes, 0);
  assert.deepEqual((await account("", second)).account.votes, []);
  assert.equal((await vote(id, true)).votes, 1);
  assert.deepEqual((await account("", first)).account.votes, []);
  assert.deepEqual((await call("/requests")).requests, [{ id, name: example.name, status: "Requested", votes: 1 }]);
  await account("/logout", first, {});
  await vote(id, true, voter, 401, first);
  assert.deepEqual(challenges, ["invalid", "request", "vote", "vote", "vote"]);
});

test("game reactions count each browser once per emoji and expose only totals", async (t) => {
  const { call, db, react, pages, messages, challenges } = await setup(t, 200);
  const page = "LiveALive";
  const read = () => call("/reactions/" + page);
  assert.deepEqual(await read(), { counts: {} });
  assert.equal(pages.calls, 0);
  const first = { active: true, counts: { "+1": 1 } };
  assert.deepEqual(await react(page), first);
  assert.deepEqual(await react(page, { voter: voter.toUpperCase() }), first);
  const other = crypto.randomUUID();
  assert.deepEqual(await react(page, { voter: other }), { active: true, counts: { "+1": 2 } });
  for (const reaction of ["heart", "hooray", "rocket"]) await react(page, { reaction });
  assert.deepEqual(await read(), { counts: { "+1": 2, heart: 1, hooray: 1, rocket: 1 } });
  const removed = { active: false, counts: { "+1": 1, heart: 1, hooray: 1, rocket: 1 } };
  assert.deepEqual(await react(page, { active: false }), removed);
  assert.deepEqual(await react(page, { active: false }), removed);
  await react(page, { voter: other, active: false });
  assert.deepEqual(await read(), { counts: { heart: 1, hooray: 1, rocket: 1 } });
  assert.equal(pages.calls, 1);
  assert.equal(challenges.length, 0);
  assert.equal(messages.length, 0);
  assert.equal(await db.prepare("SELECT voter FROM reactions WHERE voter = ?").bind(voter).first(), null);
  assert.deepEqual((await call("/requests")).requests, []);
});

test("mod reactions combine public counts and keep selections private across sign-ins", async (t) => {
  const { account, call, react, github, outbound } = await setup(t, null, loginSettings);
  const page = "mod:graveyardkeeper/41";
  const path = "/reactions/" + page;
  const first = bearer(await account("/login", {}, grant));
  const heart = { reaction: "heart", active: true };
  outbound.length = 0;
  assert.deepEqual(await account(path, first), { counts: {}, selected: [] });
  for (let i = 0; i < 2; i++) {
    assert.deepEqual(await react(page, heart), { counts: { heart: 1 }, active: true });
  }
  assert.deepEqual(await account(path, first), { counts: { heart: 1 }, selected: [] });
  for (let i = 0; i < 2; i++) {
    assert.deepEqual(await account(path, first, heart), { counts: { heart: 2 }, selected: ["heart"] });
  }
  await account(path, first, { reaction: "rocket", active: true });
  const counts = { heart: 2, rocket: 1 };
  assert.deepEqual(await call(path), { counts });
  assert.deepEqual(await call("/reactions"), { games: { [page]: counts } });
  assert.deepEqual(outbound, [site + "/UltrawideFixes/mods.json"]);
  await account("/logout", first, {});
  await account(path, first, undefined, 401);
  github.login = "renamed";
  const second = bearer(await account("/login", {}, grant));
  github.id++;
  const other = bearer(await account("/login", {}, grant));
  outbound.length = 0;
  assert.deepEqual(await account(path, second), { counts, selected: ["heart", "rocket"] });
  assert.deepEqual(await account(path, other), { counts, selected: [] });
  const remove = { reaction: "heart", active: false };
  assert.deepEqual(await account(path, other, { ...remove, voter }), { counts, selected: [] });
  await account(path, other, heart);
  for (let i = 0; i < 2; i++) {
    assert.deepEqual(await account(path, second, remove), { counts, selected: ["rocket"] });
  }
  assert.deepEqual(await react(page, remove), { counts: { heart: 1, rocket: 1 }, active: false });
  assert.deepEqual(await account(path, other), { counts: { heart: 1, rocket: 1 }, selected: ["heart"] });
  assert.deepEqual(outbound, []);
});

test("mod reactions use separate voter keys across domains and stay independent of fixes", async (t) => {
  const { account, call, db, pages, react } = await setup(t, null, loginSettings);
  const auth = bearer(await account("/login", {}, grant));
  const first = "mod:graveyardkeeper/41";
  const second = "mod:sunhaven/41";
  const linked = "mod:vampiresurvivors/79";
  pages.ids.push("VampireSurvivors");
  await account("/reactions/" + first, auth, { reaction: "heart", active: true });
  assert.deepEqual(await account("/reactions/" + second, auth), { counts: {}, selected: [] });
  await account("/reactions/" + second, auth, { reaction: "rocket", active: true });
  await account("/reactions/" + linked, auth, { reaction: "hooray", active: true });
  assert.equal(await db.prepare("SELECT COUNT(DISTINCT voter) AS n FROM reactions").first("n"), 3);
  assert.equal(await db.prepare("SELECT voter FROM reactions JOIN account_sessions USING (voter)").first(), null);
  await react("VampireSurvivors");
  assert.deepEqual(await account("/reactions/LiveALive", auth), { counts: { heart: 1 }, selected: ["heart"] });
  assert.deepEqual(await call("/reactions"), { games: {
    [first]: { heart: 1 }, [second]: { rocket: 1 }, [linked]: { hooray: 1 }, VampireSurvivors: { "+1": 1 },
  } });
});

test("mod reactions require literal keys, valid writes, the published list and the proper identity", async (t) => {
  const { account, call, db, mods, react } = await setup(t, null, loginSettings);
  const auth = bearer(await account("/login", {}, grant));
  const page = "mod:graveyardkeeper/41";
  const path = "/reactions/" + page;
  const valid = { reaction: "heart", active: true };
  for (const key of [encodeURIComponent(page), "mod:graveyardkeeper%2F41", "mod%3Agraveyardkeeper/41",
    "mod:graveyardkeeper/041", "mod:graveyardkeeper/0", "mod:GraveyardKeeper/41", page + "/1"]) {
    await react(key, {}, 404);
    await account("/reactions/" + key, auth, valid, 404);
  }
  await account(path, {}, undefined, 401);
  await account(path, {}, { ...valid, voter }, 401);
  await account(path, { ...auth, origin: "https://other.example" }, valid, 403);
  await call(path, { method: "POST" }, 403);
  await react(page, { voter: "invalid" }, 400);
  for (const bad of [{ reaction: "eyes" }, { active: 1 }]) {
    await react(page, bad, 400);
    await account(path, auth, { ...valid, ...bad }, 400);
  }
  assert.equal(mods.calls, 0);
  mods.status = 503;
  await account(path, auth, valid, 503);
  await react(page, {}, 503);
  mods.status = 200;
  await react("mod:sunhaven/79", {}, 404);
  await account("/reactions/mod:sunhaven/79", auth, valid, 404);
  assert.deepEqual(await call("/reactions"), { games: {} });
  await db.prepare("UPDATE rate_limits SET attempts = 120").run();
  await account(path, auth, valid, 429);
  await react(page, {}, 429);
  assert.deepEqual(await account(path, auth), { counts: {}, selected: [] });
});

test("two games sharing a GitHub release have independent reactions", async (t) => {
  const { call, db, react } = await setup(t);
  await react("BeautifulMysticSurvivors", { reaction: "heart" });
  assert.deepEqual(await call("/reactions/SexyMysticSurvivors"), { counts: {} });
  await react("SexyMysticSurvivors");
  assert.deepEqual(await call("/reactions/BeautifulMysticSurvivors"), { counts: { heart: 1 } });
  assert.equal(await db.prepare("SELECT count(DISTINCT voter) AS n FROM reactions").first("n"), 2);
  await react("xMysticSurvivors", {}, 404);
});

test("card totals return only positive on-site counts, grouped by game page", async (t) => {
  const { call, react } = await setup(t);
  const totals = () => call("/reactions", { headers: { origin: site } });
  assert.deepEqual(await totals(), { games: {} });
  await react("LiveALive");
  await react("LiveALive", { active: false });
  await react("BeautifulMysticSurvivors", { reaction: "heart" });
  await react("BeautifulMysticSurvivors", { reaction: "rocket" });
  await react("BeautifulMysticSurvivors", { reaction: "heart", voter: crypto.randomUUID() });
  await react("SexyMysticSurvivors");
  assert.deepEqual(await totals(), { games: {
    BeautifulMysticSurvivors: { heart: 2, rocket: 1 },
    SexyMysticSurvivors: { "+1": 1 },
  } });
});

test("game reactions require the site origin and a valid page, browser, emoji and state", async (t) => {
  const { call, mf, pages, react } = await setup(t);
  const page = "LiveALive";
  const url = "/reactions/" + page;
  const preflight = await mf.dispatchFetch(api + url, { method: "OPTIONS", headers: { origin: site } });
  assert.equal(preflight.status, 204);
  assert.equal(preflight.headers.get("access-control-allow-origin"), site);
  await call(url, { headers: { origin: "https://other.example" } }, 403);
  for (const headers of [{}, { origin: api }, { origin: "https://other.example" }]) {
    await call(url, {
      method: "POST", headers: { ...headers, "Content-Type": "application/json" },
      body: JSON.stringify({ voter, reaction: "+1", active: true }),
    }, 403);
  }
  await call(url, { method: "DELETE" }, 404);
  for (const bad of ["a/b", "%20", "a".repeat(129)]) await react(bad, {}, 404);
  for (const bad of [{ reaction: "eyes" }, { active: 1 }, { voter: "someone" }]) await react(page, bad, 400);
  assert.equal(pages.calls, 0);
  await react("Unknown", {}, 404);
  assert.deepEqual(await call(url), { counts: {} });
});

test("one-tap reactions have a separate hourly quota and requests still require verification", async (t) => {
  const { db, react, challenges, submit, vote, moderate } = await setup(t);
  const page = "LiveALive";
  await react(page);
  await db.prepare("UPDATE rate_limits SET attempts = 119").run();
  await react(page, { active: false });
  await react(page, {}, 429);
  assert.deepEqual(challenges, []);
  await submit({ token: undefined }, 400);
  const { id } = await submit();
  await moderate(id, { status: "Requested" });
  await vote(id, false);
  assert.deepEqual(challenges, ["request", "vote"]);
});

test("an unavailable or malformed game list leaves reactions unchanged and can recover", async (t) => {
  const { call, pages, react } = await setup(t);
  pages.status = 503;
  await react("LiveALive", {}, 503);
  pages.status = 200;
  pages.ids = ["LiveALive", null];
  await react("LiveALive", {}, 503);
  assert.deepEqual(await call("/reactions/LiveALive"), { counts: {} });
  pages.ids = ["LiveALive"];
  assert.deepEqual(await react("LiveALive"), { active: true, counts: { "+1": 1 } });
});

const account = { key: crypto.randomUUID().replaceAll("-", ""), steamId: "10000000000000000" };
const libraryBindings = { LIBRARY_SYNC_TOKEN: syncToken, STEAM_LIBRARY: JSON.stringify(account) };
const admin = { headers: { authorization } };
const game = { name: "An extra game", store: "Epic Games" };

test("Playnite has write-only access and the public site cannot query library data", async (t) => {
  const { call, sync, syncSteam, submit, moderate, mf } = await setup(t, null, libraryBindings);
  await call("/admin/library", {}, 401);
  await sync([game], 401, { authorization });
  await sync([game], 401, { authorization: "" });
  for (const path of ["/admin/requests", "/admin/library"]) {
    await call(path, { headers: { authorization: syncAuth } }, 401);
    await call(path, { headers: { authorization, origin: site } }, 403);
  }
  await sync([game], 403, { origin: site });
  await syncSteam(401, syncAuth);
  assert.deepEqual(await call("/admin/library", admin),
    { syncedAt: null, steamSyncedAt: null, playniteSyncedAt: null, games: [] });
  const { id } = await submit();
  assert.equal((await call("/admin/requests", admin))[0].ownership.status, "unavailable");
  await syncSteam();
  const response = await mf.dispatchFetch(api + "/admin/library", admin);
  assert.match(response.headers.get("cache-control"), /no-store/);
  assert.equal(response.headers.has("access-control-allow-origin"), false);
  const { syncedAt, games } = await response.json();
  assert.ok(Number.isFinite(Date.parse(syncedAt)));
  assert.deepEqual(games, [{ name: "A different title", store: "Steam" }]);
  const [row] = await call("/admin/requests", admin);
  assert.deepEqual(row.ownership, { status: "exact", stores: ["Steam"], syncedAt });
  await moderate(id, { status: "Requested" });
  assert.deepEqual((await call("/requests")).requests, [{ id, name: example.name, status: "Requested", votes: 1 }]);
});

test("disabled library sync refuses updates", async (t) => {
  const { sync, syncSteam } = await setup(t);
  await sync([game], 401);
  await syncSteam(503);
});

test("the daily trigger imports Steam when Playnite is offline", async (t) => {
  const { call, mf, steam } = await setup(t, null, libraryBindings);
  const worker = await mf.getWorker();
  const { triggers } = JSON.parse(readFileSync(new URL("../wrangler.json", import.meta.url), "utf8"));
  await worker.scheduled({ cron: triggers.crons[0] });
  assert.equal(steam.calls.length, 1);
  const library = await call("/admin/library", admin);
  assert.equal(library.playniteSyncedAt, null);
  assert.ok(library.steamSyncedAt);
  assert.deepEqual(library.games, [{ name: "A different title", store: "Steam" }]);
});

test("Steam keeps its own snapshot, distinct IDs and credentials through failures and Playnite refreshes", async (t) => {
  const { call, sync, syncSteam, steam, db, submit } = await setup(t, null, libraryBindings);
  steam.games.push({ ...steam.games[0], appid: 43 });
  await submit();
  await sync([game]);
  assert.deepEqual(await syncSteam(), { ok: true, count: 2 });
  const request = steam.calls[0];
  assert.equal(request.headers.get("x-webapi-key"), account.key);
  assert.ok(!request.url.includes(account.key));
  const url = new URL(request.url);
  assert.equal(url.pathname, "/IPlayerService/GetOwnedGames/v1/");
  assert.equal(url.searchParams.get("steamid"), account.steamId);
  assert.equal(url.searchParams.get("include_played_free_games"), "0");
  assert.equal(url.searchParams.get("include_appinfo"), "1");
  assert.equal((await db.prepare("SELECT COUNT(*) AS n FROM library_games WHERE source = 'steam'").first()).n, 2);
  const saved = await call("/admin/library", admin);
  assert.ok(saved.steamSyncedAt && saved.playniteSyncedAt);
  assert.ok(saved.games.some(g => g.name === game.name));
  steam.status = 403;
  await syncSteam(502);
  steam.status = 200;
  steam.count = 3;
  await syncSteam(502);
  steam.count = 0;
  steam.games = [];
  await syncSteam(502);
  assert.deepEqual(await call("/admin/library", admin), saved);
  await sync([{ name: example.name, store: "GOG" }]);
  const [row] = await call("/admin/requests", admin);
  assert.deepEqual(row.ownership, { status: "exact", stores: ["Steam"], syncedAt: saved.steamSyncedAt });
  steam.count = 1;
  steam.games = [{ name: "New title", appid: 99 }];
  await syncSteam();
  assert.deepEqual((await call("/admin/requests", admin))[0].ownership.stores, ["GOG"]);
  assert.equal((await db.prepare("SELECT COUNT(*) AS n FROM library_parts").first()).n, 0);
});

test("cross-store title matches are tentative and never persist after replacement", async (t) => {
  const { sync, call, submit } = await setup(t, null, libraryBindings);
  await submit({ name: "Moon: Garden" });
  await sync([{ name: "Móon Garden", store: "GOG" }, { name: "Moon-Garden", store: "Epic Games" }]);
  const match = async () => (await call("/admin/requests", admin))[0].ownership;
  const possible = await match();
  assert.equal(possible.status, "possible");
  assert.deepEqual(possible.stores.sort(), ["Epic Games", "GOG"]);
  await sync([{ name: "Another game", store: "GOG" }]);
  assert.equal((await match()).status, "missing");
  assert.deepEqual((await match()).stores, []);
});

test("an incomplete, malformed or out-of-order upload leaves the last complete library intact", async (t) => {
  const { sync, call } = await setup(t, null, libraryBindings);
  await sync([game]);
  const saved = await call("/admin/library", admin);
  for (const games of [[], [null], [{ ...game, name: "" }], [{ ...game, store: "Steam" }],
    [{ ...game, appId: "no" }], Array(501).fill(game)]) await sync(games, 400);
  const part = (id, index) => ({
    "X-Library-Sync": id, "X-Library-Parts": "2", "X-Library-Part": String(index),
  });
  const id = crypto.randomUUID();
  const games = Array.from({ length: 500 }, (_, i) => ({ name: "Test " + i, store: "Epic Games" }));
  await sync(games, 200, part(id, 1));
  await sync([game], 409, part(crypto.randomUUID(), 2));
  await sync([], 400, part(id, 2));
  assert.deepEqual(await call("/admin/library", admin), saved);
  const next = crypto.randomUUID();
  await sync(games, 200, part(next, 1));
  await sync([game], 409, part(id, 2));
  await sync([{ name: "Final", store: "GOG" }], 200, part(next, 2));
  const actual = await call("/admin/library", admin);
  assert.equal(actual.games.length, 501);
  assert.deepEqual(actual.games[0], { name: "Final", store: "GOG" });
  assert.ok(!actual.games.some(g => g.name === game.name));
});

test("Discord gets one private summary per new request, without mentions or report details", async (t) => {
  const { submit, vote, moderate, messages } = await setup(t, 200);
  const fixes = "Private notes on a fix";
  const antiCheat = "Only in multiplayer";
  const { id } = await submit({ fixes, antiCheat });
  await t.waitFor(() => assert.equal(messages.length, 1));
  const [{ url, method, body }] = messages;
  assert.equal(url, webhook + "?wait=true");
  assert.equal(method, "POST");
  assert.deepEqual(body.allowed_mentions, { parse: [] });
  assert.equal(body.embeds.length, 1);
  const embed = JSON.stringify(body.embeds[0]);
  for (const value of [example.name, example.resolution, antiCheat, api + "/"]) assert.ok(embed.includes(value));
  for (const value of [example.store, example.problem, fixes, voter, moderator, webhook]) {
    assert.ok(!JSON.stringify(body).includes(value));
  }
  await submit({}, 409);
  await moderate(id, { status: "Requested" });
  await vote(id, false);
  assert.equal(messages.length, 1);
});

test("a Discord error leaves the pending request and vote intact", async (t) => {
  const { submit, call, messages } = await setup(t, 404);
  const { id } = await submit();
  await t.waitFor(() => assert.equal(messages.length, 1));
  const [entry] = await call("/admin/requests", { headers: { authorization } });
  assert.equal(entry.id, id);
  assert.equal(entry.status, "Pending");
  assert.equal(entry.votes, 1);
});

async function discordApp(t) {
  const keys = await crypto.subtle.generateKey("Ed25519", true, ["sign", "verify"]);
  const app = "100000000000000001", guild = "200000000000000001", channel = "300000000000000001";
  const user = "400000000000000001", token = crypto.randomUUID();
  const worker = await setup(t, 200, {
    ...libraryBindings,
    DISCORD_APP_ID: app, DISCORD_GUILD_ID: guild, DISCORD_CHANNEL_ID: channel, DISCORD_USER_ID: user,
    DISCORD_BOT_TOKEN: token,
    DISCORD_PUBLIC_KEY: Buffer.from(await crypto.subtle.exportKey("raw", keys.publicKey)).toString("hex"),
  });
  async function interact(payload, invalid = false) {
    const body = JSON.stringify({ application_id: app, ...payload });
    const timestamp = String(Math.floor(Date.now() / 1000));
    const bytes = new TextEncoder().encode(timestamp + body);
    const signature = Buffer.from(await crypto.subtle.sign("Ed25519", keys.privateKey, bytes));
    if (invalid) signature[0] ^= 1;
    const response = await worker.mf.dispatchFetch(api + "/discord/interactions", {
      method: "POST", body, headers: {
        "Content-Type": "application/json", "X-Signature-Timestamp": timestamp,
        "X-Signature-Ed25519": signature.toString("hex"),
      },
    });
    assert.equal(response.status, invalid ? 401 : 200);
    if (!invalid) return response.json();
  }
  async function request(name, details = {}) {
    const { id } = await worker.submit({ name, store: "https://example.org/" + name, ...details });
    await t.waitFor(() => assert.equal(worker.messages.length, id));
    const message = worker.messages.at(-1);
    assert.equal(message.url, `https://discord.com/api/v10/channels/${channel}/messages`);
    assert.equal(message.auth, "Bot " + token);
    assert.deepEqual(message.body.allowed_mentions, { parse: [] });
    const buttons = message.body.components.flatMap(row => row.components.map(b => b.custom_id));
    for (const action of ["approve", "decline", "close", "review"]) {
      assert.ok(buttons.includes(`request:${id}:${action}`));
    }
    return (action, overrides = {}) => interact({
      type: 3, guild_id: guild, channel_id: channel, member: { user: { id: user } },
      message: { ...message.body, id: message.id, author: { id: app } },
      data: { component_type: 2, custom_id: `request:${id}:${action}` }, ...overrides,
    });
  }
  return { ...worker, interact, request };
}

test("only the moderator's ephemeral Review reply contains the current library match", async (t) => {
  const { request, messages, sync, syncSteam, steam } = await discordApp(t);
  await syncSteam();
  const click = await request("Game from the form", { store: example.store });
  const privateInfo = /Steam|GOG|In your library|Possible match/i;
  assert.doesNotMatch(JSON.stringify(messages[0].body), privateInfo);
  const review = await click("review");
  assert.equal(review.data.flags, 64);
  assert.match(JSON.stringify(review.data.embeds), /Steam/);
  steam.games = [{ appid: 43, name: "Another game" }];
  await syncSteam();
  await sync([{ name: "Game from the form", store: "GOG" }]);
  assert.match(JSON.stringify((await click("review")).data.embeds), /GOG/);
  assert.doesNotMatch(JSON.stringify(await click("review", { member: null })), privateInfo);
  assert.doesNotMatch(JSON.stringify(await click("approve")), privateInfo);
});

test("Discord verifies signatures and limits the controls to one user, server and channel", async (t) => {
  const { interact, request, call, vote, messages } = await discordApp(t);
  await interact({ type: 1 }, true);
  assert.equal((await interact({ type: 1 })).type, 1);
  const click = await request("First", { problem: "• Cropped menus\n\nPrivate report", fixes: "Old fix" });
  const card = JSON.stringify(messages[0].body);
  assert.match(card, /Cropped menus/);
  assert.doesNotMatch(card, /Private report|Old fix/);
  const other = "400000000000000002";
  for (const override of [
    { member: { user: { id: other } } }, { guild_id: other }, { channel_id: other },
    { application_id: other }, { member: null },
    { message: { id: "500000000000000000", author: { id: other } } },
  ]) {
    const denial = await click("approve", override);
    assert.equal(denial.type, 4);
    assert.equal(denial.data.flags, 64);
    assert.doesNotMatch(JSON.stringify(await click("review", override)), /Private report|Old fix/);
  }
  const review = await click("review");
  assert.equal(review.type, 4);
  assert.equal(review.data.flags, 64);
  assert.match(review.data.embeds[0].description, /Private report/);
  assert.match(review.data.embeds[1].description, /Old fix/);
  assert.deepEqual((await call("/requests")).requests, []);
  const accepted = await click("approve");
  assert.equal(accepted.type, 7);
  assert.deepEqual(accepted.data.components, []);
  await click("close");
  assert.deepEqual((await call("/requests")).requests, [{ id: 1, name: "First", status: "Requested", votes: 1 }]);
  await vote(1, true, crypto.randomUUID());
});

test("Discord decline stops voting, close stays private and stale buttons respect dashboard decisions", async (t) => {
  const { request, call, vote, moderate } = await discordApp(t);
  const first = await request("First"), second = await request("Second"), third = await request("Third");
  assert.equal((await first("decline")).type, 7);
  assert.equal((await second("close")).type, 7);
  await moderate(3, { status: "Planned" });
  await third("decline");
  await vote(1, true, voter, 409);
  const entries = await call("/admin/requests", { headers: { authorization } });
  assert.deepEqual(entries.sort((a, b) => a.id - b.id).map(row => row.status), ["Declined", "Closed", "Planned"]);
  assert.deepEqual((await call("/requests")).requests.map(row => row.status), ["Declined", "Planned"]);
});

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

test("requests are text only, including from older clients", async (t) => {
  const { call, submit, messages } = await setup(t, 200);
  const file = new Blob(["attachment"], { type: "image/jpeg" });
  await submit({ screenshot: file }, 400);
  await submit({ other: file }, 400);
  await submit({ screenshot: "old client" }, 400);
  assert.deepEqual(await call("/admin/requests", { headers: { authorization } }), []);
  assert.equal(messages.length, 0);
});

test("moderation, anonymous voting, de-duplication and privacy", async (t) => {
  const { db, call, submit, vote, moderate, messages } = await setup(t);
  const fixes = "https://example.org/old-fix stopped working with patch 2.";
  await submit({ fixes: "x".repeat(2001) }, 400);
  assert.deepEqual(await submit({ fixes }), { id: 1, status: "Pending" });
  await submit({ name: "Alternate name", store: example.store + "Game/?lang=en" }, 409);
  await submit({ name: "À-game", store: "https://example.org/other" }, 409);
  assert.deepEqual(await call("/requests"), { requests: [], uploads: false });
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
  assert.equal(messages.length, 0, "Discord stays disabled without a webhook");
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

test("only the configured collection origin can submit requests and sign in", async (t) => {
  const { account, mf, submit } = await setup(t, null, loginSettings);
  const origin = "https://legacy.example";
  const response = await mf.dispatchFetch(api + "/requests/1/vote", { method: "OPTIONS", headers: { origin } });
  assert.equal(response.status, 403);
  assert.equal(response.headers.has("Access-Control-Allow-Origin"), false);
  await submit({}, 403, { origin });
  await account("/login", { origin }, grant, 403);
  await account("/login", {}, grant);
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

test("collection revisions keep drafts private and notify only after owner approval", async t => {
  const {account,github,pages,call} = await setup(t,null,loginSettings);
  const ids = ["mod:demo/1","mod:demo/2"];
  pages.projects = {demo:{kind:"mod",status:"listed",steam:12}};
  pages.listings = Object.fromEntries(ids.map(key=>[key,{listed:true,project:"demo",game:"Demo",version:"1"}]));
  const author = bearer(await account("/login",{},grant));
  github.id = 10510767;
  github.login = "manager";
  const owner = bearer(await account("/login",{},grant));
  const edit = (data,status) => account("/collections",author,data,status);
  const review = (data,status) => account("/manage/collections",owner,data,status);
  const publicList = async () => (await call("/collections")).published;
  const draft = {title:"Demo pack",description:"My picks",configuration:"F1",pages:ids,action:"save"};
  await account("/collections",{},draft,401);
  await edit({...draft,pages:[ids[0],ids[0]]},400);
  await edit({...draft,pages:[ids[0],"mod:another/2"]},400);
  await edit({...draft,pages:["mod:demo/3"]},409);
  const {id} = await edit(draft);
  assert.equal((await review()).mine.length,0);
  await account("/collections",owner,{...draft,id,revision:1},409);
  const submit = {...draft,id,revision:1,action:"submit"};
  await edit(submit);
  await account("/manage/collections",author,undefined,403);
  await call("/admin/collections",{headers:{authorization}},403);
  assert.deepEqual(await publicList(),[]);
  await review({id,revision:2,action:"changes",feedback:"Clarify"});
  assert.equal((await edit()).mine[0].feedback,"Clarify");
  await edit({...submit,revision:3});
  await review({id,revision:2,action:"approve"},409);
  await review({id,revision:4,action:"approve"});
  await review({id,revision:5,action:"feature"});
  await edit({id,action:"like",active:true});
  await edit({id,action:"follow",active:true});
  assert.equal((await publicList())[0].likes,1);
  assert.equal((await publicList())[0].featured,1);
  await edit({...draft,id,revision:6,title:"Secret edit"});
  assert(!JSON.stringify(await review()).includes("Secret edit"));
  await edit({...submit,revision:7,title:"New name"});
  assert.equal((await publicList())[0].title,"Demo pack");
  await review({id,revision:8,action:"approve"});
  const [item] = (await account("/feed",author)).items;
  assert.equal(item.name,"New name");
  assert(item.unread);
  await account("/feed/read",author,{items:[item]});
  assert(!(await account("/feed",author)).items[0].unread);
  await review({id,revision:9,action:"unpublish"});
  assert.deepEqual(await publicList(),[]);
  assert.deepEqual((await account("/feed",author)).items,[]);
  await edit({...submit,revision:10});
  await review({id,revision:11,action:"reject"});
  assert.equal((await edit()).mine[0].state,"rejected");
});

test("library imports, filters, recent views and reactions stay scoped to the account",async t=>{
  const {account,github}=await setup(t,null,loginSettings);
  const auth=bearer(await account("/login",{},grant));
  const library=(data,status)=>account("/library",auth,data,status);
  const page="mod:graveyardkeeper/41";
  await account("/library",{},undefined,401);
  await library({action:"import",pages:["LiveALive","Missing"]},404);
  assert.deepEqual((await account("",auth)).account.saved,[]);
  await library({action:"import",pages:["LiveALive",page,page]});
  await library({action:"import",pages:[page]});
  await library({action:"collection",ref:"starter:sunhaven",active:true});
  await library({action:"view",section:"mods",query:"Keeper",game:"graveyardkeeper",sort:"reactions",layout:"list"});
  await library({action:"recent",page});
  await library({action:"recent",page});
  const profile=(await account("",auth)).account;
  assert.equal(profile.views.mods.query,"Keeper");
  assert.equal(profile.views.mods.sort,"reactions");
  assert.equal(profile.saved.length,2);
  assert.deepEqual(profile.collections,["starter:sunhaven"]);
  await account("/reactions/"+page,auth,{reaction:"heart",active:true});
  const selected=await account("/reactions/LiveALive",auth);
  const result=await library();
  assert.deepEqual(result.reactions.LiveALive,selected.selected);
  assert.deepEqual(result.reactions[page],["heart"]);
  assert.equal(result.recent.length,1);
  github.id=67;
  const other=bearer(await account("/login",{},grant));
  assert.deepEqual((await account("/library",other)).reactions,{});
  assert.deepEqual((await account("/library",other)).recent,[]);
  await library({action:"clear"});
  assert.deepEqual((await library()).recent,[]);
});

test("private snapshots require the link and stay frozen until replaced or revoked",async t=>{
  const {account,github,call,pages}=await setup(t,null,loginSettings);
  pages.projects={demo:{kind:"mod",status:"listed"}};
  pages.listings={"mod:demo/1":{listed:true,project:"demo",game:"Test",version:"1"}};
  const auth=bearer(await account("/login",{},grant));
  const act=(d,status)=>account("/collections",auth,d,status);
  const draft={action:"save",pages:["mod:demo/1"],title:"Private",description:"Snapshot",configuration:""};
  const {id}=await act(draft);
  const share={id,action:"share",revision:1};
  const read=(token,status)=>call("/shared",{method:"POST",headers:{"Content-Type":"application/json",origin:site},body:JSON.stringify({token})},status);
  const {token}=await act(share);
  assert.equal((await read(token)).title,"Private");
  assert.equal((await act()).mine[0].shared,true);
  assert.deepEqual((await call("/collections")).published,[]);
  github.id=75;
  const other=bearer(await account("/login",{},grant));
  await account("/collections",other,share,409);
  await act({...draft,id,revision:1,title:"New draft"});
  assert.equal((await read(token)).title,"Private");
  const next=await act({...share,revision:2});
  await read(token,404);
  assert.equal((await read(next.token)).title,"New draft");
  await act({id,revision:2,action:"revoke"});
  await read(next.token,404);
});
