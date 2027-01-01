import { AccountError, accountData, authenticate, changeGame, hash, signIn, siteSession, validPage, isOwner } from "./account.js";
import { maintenance, verifyListing, compatibility, compatibilityIndex, updateFeed, followHub, hubPages,
  captureMetrics, trends } from "./maintenance.js";
import { handleInteraction, notifyDiscord } from "./discord.js";
import { githubReactions } from "./github-reactions.js";
import { collectionList, changeCollection, reviewCollection, sharedCollection } from "./collections.js";
import { libraryData, changeLibrary } from "./personal.js";
import { libraryPart, lookupOwnership, readLibrary, saveLibraryPart, steamConfig, syncSteam } from "./library.js";
import { deleteScreenshot, getScreenshot, ScreenshotError } from "./screenshots.js";

const statuses = ["Pending", "Requested", "Planned", "In progress", "Declined", "Closed"];
const acceptingVotes = "status IN ('Requested', 'Planned', 'In progress')";
const turnstileTestSecret = "1x0000000000000000000000000000000AA";
const localHosts = new Set(["127.0.0.1", "localhost", "[::1]"]);
const utf8 = new TextEncoder();

class HttpError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}

function field(value, label, limit) {
  if (typeof value !== "string" || !value.trim() || value.length > limit || value.includes("\0")) {
    throw new HttpError(400, `Enter a valid ${label} (up to ${limit} characters).`);
  }
  return value.trim();
}

async function readBody(request, limit) {
  const large = new HttpError(413, "The submission is too large.");
  if (Number(request.headers.get("Content-Length")) > limit) throw large;
  if (!request.body) throw new HttpError(400, "Missing submission.");
  const chunks = [];
  let size = 0;
  for await (const chunk of request.body) {
    size += chunk.byteLength;
    if (size > limit) throw large;
    chunks.push(chunk);
  }
  return new Blob(chunks);
}

async function body(request, multipart = false, limit = multipart ? 32_768 : 8192) {
  const type = request.headers.get("Content-Type") || "";
  if (type.split(";")[0].toLowerCase() !== (multipart ? "multipart/form-data" : "application/json")) {
    throw new HttpError(415, "Unsupported submission format.");
  }
  const payload = await readBody(request, limit);
  try {
    const data = new Response(payload, { headers: { "Content-Type": type } });
    if (multipart) return await data.formData();
    const json = await data.json();
    if (json && typeof json === "object" && !Array.isArray(json)) return json;
  } catch {
    // Return the same error for malformed JSON and malformed multipart uploads.
  }
  throw new HttpError(400, "Invalid submission.");
}

function requireBrowser(voter) {
  if (typeof voter !== "string" || !/^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/i.test(voter)) {
    throw new HttpError(400, "Missing browser identifier.");
  }
}

async function verify(request, env, action, voter, token, session) {
  requireBrowser(voter);
  const secret = env.TURNSTILE_SECRET;
  const host = new URL(env.SITE_ORIGIN).hostname;
  const testing = secret === turnstileTestSecret;
  if (!secret || (testing && (!localHosts.has(host) || !localHosts.has(new URL(request.url).hostname)))) {
    throw new HttpError(503, "Verification is not configured.");
  }
  const ip = request.headers.get("CF-Connecting-IP");
  const form = new URLSearchParams({ secret, response: field(token, "verification token", 2048) });
  if (ip) form.set("remoteip", ip);
  const response = await fetch("https://challenges.cloudflare.com/turnstile/v0/siteverify", {
    method: "POST", body: form, signal: AbortSignal.timeout(8000),
  });
  if (!response.ok) throw new HttpError(503, "Verification is unavailable. Try again later.");
  const result = await response.json();
  // Cloudflare's local test keys always return example.com and omit the action.
  if (result.success !== true || (!testing && (result.hostname !== host || result.action !== action))) {
    throw new HttpError(403, "Verification failed. Try again.");
  }

  await limitChanges(request, env, action, voter);
  return session?.voter || hash(voter.toLowerCase());
}

async function limitChanges(request, env, action, voter) {
  // Use a separate, short-lived identifier per action. Never store raw addresses.
  const address = request.headers.get("CF-Connecting-IP") || voter.toLowerCase();
  const hour = Math.floor(Date.now() / 3_600_000);
  const visitor = await hash([env.TURNSTILE_SECRET, hour, action, address].join("/"));
  const [, quota] = await env.DB.batch([
    env.DB.prepare("DELETE FROM rate_limits WHERE hour < ?").bind(hour),
    env.DB.prepare(`INSERT INTO rate_limits (hour, visitor, attempts) VALUES (?, ?, 1)
      ON CONFLICT(hour, visitor) DO UPDATE SET attempts = attempts + 1
      WHERE attempts < ? RETURNING attempts`).bind(hour, visitor, action === "request" ? 5 : 120),
  ]);
  if (!quota.results.length) throw new HttpError(429, "Hourly limit reached. Try again later.");
}

function storeLink(value) {
  const link = field(value, "store link", 512);
  const invalid = new HttpError(400, "Enter an HTTPS link to the game's store page.");
  if (!URL.canParse(link)) throw invalid;
  const url = new URL(link);
  if (url.protocol !== "https:" || url.username || url.password) throw invalid;
  const path = url.pathname.replace(/\/+$/, "");
  if (url.hostname === "store.steampowered.com") {
    const steam = path.match(/^\/app\/(\d+)(?:\/|$)/i);
    if (!steam) throw invalid;
    return [url.href, "steam:" + steam[1]];
  }
  return [url.href, url.origin + path];
}

const duplicate = () => new HttpError(409, "That game has already been submitted.");

async function submit(request, env, ctx) {
  const form = await body(request, true);
  for (const [key, value] of form) {
    if (key === "screenshot" || typeof value !== "string") {
      throw new HttpError(400, "Game requests no longer accept attachments. Refresh the page and try again.");
    }
  }
  const name = field(form.get("name"), "game name", 120);
  const nameKey = name.normalize("NFKD").toLowerCase().replace(/[^\p{L}\p{N}]/gu, "");
  if (!nameKey || /[\r\n]/.test(name)) throw new HttpError(400, "Enter a game name.");
  const [store, storeKey] = storeLink(form.get("store"));
  const resolution = field(form.get("resolution"), "resolution", 64);
  const antiCheat = form.get("antiCheat");
  if (!["Yes", "Only in multiplayer", "No", "Not sure"].includes(antiCheat)) {
    throw new HttpError(400, "Please answer the anti-cheat question. Refresh the page if you don't see it.");
  }
  const problem = field(form.get("problem"), "description", 3000);
  const fixes = form.get("fixes")?.trim() || "";
  if (fixes.length > 2000) throw new HttpError(400, "Keep existing fixes under 2,001 characters.");
  const session = request.headers.has("Authorization") ? await authenticate(request, env) : null;
  const voter = await verify(request, env, "request", form.get("voter"), form.get("token"), session);
  const db = env.DB;
  const existing = await db.prepare(`SELECT id FROM requests
    WHERE status <> 'Closed' AND (name_key = ? OR store_key = ?) LIMIT 1`).bind(nameKey, storeKey).first();
  if (existing) throw duplicate();

  // Both writes commit together. Unique indexes also catch simultaneous requests.
  const [created] = await db.batch([
    db.prepare(`INSERT INTO requests (name, name_key, store, store_key, resolution, anti_cheat, problem, fixes, owner)
      VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?) RETURNING id`)
      .bind(name, nameKey, store, storeKey, resolution, antiCheat, problem, fixes, session?.voter ?? null),
    db.prepare(`INSERT INTO votes (request_id, voter)
      SELECT id, ? FROM requests WHERE name_key = ? AND status = 'Pending'`).bind(voter, nameKey),
  ]);
  const id = created.results[0].id;

  if (env.DISCORD_WEBHOOK_URL || env.DISCORD_BOT_TOKEN) {
    ctx.waitUntil(notifyDiscord(env, {
      id, name, resolution, antiCheat, problem, dashboard: new URL("/", request.url).href,
    }));
  }
  return Response.json({ id, status: "Pending" }, { status: 201 });
}

async function vote(request, env, id) {
  const { voter, token, voted } = await body(request);
  if (typeof voted !== "boolean") throw new HttpError(400, "Choose whether to vote.");
  const session = request.headers.has("Authorization") ? await authenticate(request, env) : null;
  const user = await verify(request, env, "vote", voter, token, session);
  const db = env.DB;
  const eligible = `SELECT id FROM requests WHERE id = ? AND ${acceptingVotes}`;
  const update = voted
    ? db.prepare(`INSERT OR IGNORE INTO votes (request_id, voter) SELECT id, ? FROM (${eligible})`)
    : db.prepare(`DELETE FROM votes WHERE voter = ? AND request_id IN (${eligible})`);
  const [, result] = await db.batch([
    update.bind(user, id),
    db.prepare(`SELECT votes FROM requests WHERE id = ? AND ${acceptingVotes}`).bind(id),
  ]);
  if (!result.results.length) throw new HttpError(409, "This request is not open for voting.");
  return Response.json({ votes: result.results[0].votes, voted });
}

// Cache just the IDs from the two public lists published by the Pages build.
const catalogs = new Map();
function modPage(mod) {
  if (typeof mod?.domain !== "string" || !/^[a-z0-9-]+$/.test(mod.domain) ||
      !Number.isSafeInteger(mod.id) || mod.id < 1) return null;
  return `mod:${mod.domain}/${mod.id}`;
}

async function checkPage(env, page) {
  const mod = page.startsWith("mod:");
  const file = mod ? "mods.json" : "reaction-pages.json";
  let catalog = catalogs.get(file);
  if (catalog?.origin !== env.SITE_ORIGIN || catalog.expires <= Date.now()) {
    const url = new URL("/UltrawideFixes/" + file, env.SITE_ORIGIN);
    try {
      const response = await fetch(url, { signal: AbortSignal.timeout(5000), redirect: "manual" });
      const rows = response.ok && await response.json();
      if (!Array.isArray(rows) || !rows.length) throw new Error("Missing catalog");
      const ids = mod ? rows.map(modPage) : rows;
      if (!ids.every(id => typeof id === "string")) throw new Error("Invalid catalog");
      catalog = { origin: env.SITE_ORIGIN, expires: Date.now() + 300_000, pages: new Set(ids) };
      catalogs.set(file, catalog);
    } catch {
      throw new HttpError(503, `Couldn’t check the ${mod ? "mod" : "game"} list. Try again later.`);
    }
  }
  if (!catalog.pages.has(page)) throw new HttpError(404, mod ? "Mod not found." : "Game not found.");
}

async function reactions(request, env, page, session) {
  const db = env.DB;
  // Give each account a different key per mod, separate from browser reactions.
  const accountKey = session && await hash(page + "/account/" + session.voter);
  let change, active;
  if (request.method === "POST") {
    if (request.headers.get("Origin") !== env.SITE_ORIGIN) throw new HttpError(403, "Origin not allowed.");
    const data = await body(request);
    const { voter, reaction } = data;
    active = data.active;
    if (!["+1", "heart", "hooray", "rocket"].includes(reaction) || typeof active !== "boolean") {
      throw new HttpError(400, "Choose a valid reaction.");
    }
    if (!session) requireBrowser(voter);
    await limitChanges(request, env, "reaction", session?.voter ?? voter);
    await checkPage(env, page);
    const key = accountKey ?? await hash(page + "/" + voter.toLowerCase());
    change = (active
      ? db.prepare("INSERT OR IGNORE INTO reactions (page, reaction, voter) VALUES (?, ?, ?)")
      : db.prepare("DELETE FROM reactions WHERE page = ? AND reaction = ? AND voter = ?"))
      .bind(page, reaction, key);
  }

  // Look up just the current account's selections alongside the four public totals.
  const totals = session
    ? db.prepare(`SELECT c.reaction, c.total, r.voter IS NOT NULL AS selected
        FROM reaction_counts c LEFT JOIN reactions r
          ON r.page = c.page AND r.reaction = c.reaction AND r.voter = ?
        WHERE c.page = ? AND c.total > 0 ORDER BY c.reaction`).bind(accountKey, page)
    : db.prepare("SELECT reaction, total FROM reaction_counts WHERE page = ? AND total > 0").bind(page);
  const { results } = change ? (await db.batch([change, totals]))[1] : await totals.all();
  const counts = Object.fromEntries(results.map(row => [row.reaction, row.total]));
  if (session) return Response.json({ counts, selected: results.filter(row => row.selected).map(row => row.reaction) });
  return Response.json({ counts, active });
}

function authorize(request, token) {
  const auth = utf8.encode(request.headers.get("Authorization") || "");
  const expected = utf8.encode("Bearer " + token);
  if (!token || token.length < 32 || auth.length !== expected.length || !crypto.subtle.timingSafeEqual(auth, expected)) {
    throw new HttpError(401, "Authentication required.");
  }
}

async function moderate(request, env, url, owner = false) {
  const db = env.DB;
  if (request.method === "PUT" && url.pathname === "/admin/issues") {
    authorize(request, env.BUG_SYNC_TOKEN);
    const { items } = await body(request, false, 1_048_576);
    const refs = new Set();
    const statuses = ["new","investigating","known_issue","needs_more_info","fixed","duplicate","not_a_bug","wont_fix"];
    if (!Array.isArray(items) || !items.length) throw new HttpError(400, "Missing issue list.");
    for (const row of items) {
      if (!row || typeof row !== "object" || Object.keys(row).length !== 9 ||
          !["github","nexus","state","status","title","page","updated"].every(k => typeof row[k] === "string") ||
          (!row.github && !row.nexus) || refs.has(row.id) ||
          row.id !== (row.nexus ? "n:" + row.nexus : "g:" + row.github) ||
          (row.github ? !/^[\w.-]+#[1-9]\d*$/.test(row.github) || !["open","closed"].includes(row.state) : row.state) ||
          (row.nexus ? !/^\d+$/.test(row.nexus) || !statuses.includes(row.status) || !row.page.startsWith("mod:") : row.status) ||
          (row.page && !validPage(row.page)) || row.title.length > 450 || row.updated.length > 48 ||
          !Number.isFinite(Date.parse(row.updated)) || !Array.isArray(row.similar) || row.similar.length > 10) {
        throw new HttpError(400, "Invalid inbox entry.");
      }
      refs.add(row.id);
    }
    if (items.some(row => row.similar.some(id => !refs.has(id) || id === row.id))) {
      throw new HttpError(400, "Unknown related issue.");
    }
    await db.prepare("INSERT OR REPLACE INTO issue_inbox VALUES(1,unixepoch(),?)").bind(JSON.stringify(items)).run();
    return Response.json({ok:true});
  }
  if (request.method === "PUT" && url.pathname === "/admin/bugs") {
    authorize(request, env.BUG_SYNC_TOKEN);
    const data = await body(request, false, 65536);
    const fields = new Set(["new", "investigating", "known_issue", "needs_more_info", "fixed",
      "duplicate", "not_a_bug", "wont_fix", "private", "hidden"]);
    for (const [key, counts] of Object.entries(data)) {
      if (!/^[a-z0-9_-]{1,64}\/\d{1,12}$/.test(key) || !counts || typeof counts !== "object" ||
          Array.isArray(counts) || Object.entries(counts).some(([field, n]) =>
            !fields.has(field) || !Number.isSafeInteger(n) || n < 0 || n > 1000000)) {
        throw new HttpError(400, "Invalid Nexus counts.");
      }
    }
    await db.prepare("INSERT OR REPLACE INTO nexus_bugs VALUES(1, unixepoch(), ?)").bind(JSON.stringify(data)).run();
    return Response.json({ ok: true });
  }
  // The Playnite credential can only upload. It never grants access to reports or the library.
  if (request.method === "PUT" && url.pathname === "/admin/library") {
    authorize(request, env.LIBRARY_SYNC_TOKEN);
    const upload = libraryPart(request.headers, await body(request, false, 1_048_576));
    if (!upload) throw new HttpError(400, "Invalid library upload.");
    if (!await saveLibraryPart(db, upload)) throw new HttpError(409, "Restart the library upload.");
    return Response.json({ ok: true });
  }

  if (!owner) authorize(request, env.ADMIN_TOKEN);
  if (url.pathname === "/admin/collections") {
    if (!owner) throw new HttpError(403,"Owner access required.");
    if (request.method === "GET") return collectionList(env,null,true);
    if (request.method === "POST") return reviewCollection(env,await body(request));
    throw new HttpError(405,"Unsupported method.");
  }
  if (url.pathname === "/admin/roadmap") {
    if (!owner) throw new HttpError(403,"Owner access required.");
    if (request.method === "GET") {
      const rows = await db.prepare("SELECT id,section,topic,task,done,revision FROM roadmap ORDER BY id").all();
      return Response.json(rows.results);
    }
    if (request.method !== "POST") throw new HttpError(405,"Unsupported method.");
    const {id,done,revision} = await body(request);
    if (!Number.isSafeInteger(id) || id < 1 || !Number.isSafeInteger(revision) || revision < 0 ||
        typeof done !== "boolean") throw new HttpError(400,"Invalid roadmap update.");
    const result = await db.prepare("UPDATE roadmap SET done=?, revision=revision+1 WHERE id=? AND revision=?")
      .bind(Number(done),id,revision).run();
    if (!result.meta.changes) throw new HttpError(409,"This task changed on another device. Refresh to see the latest version.");
    return Response.json({revision:revision+1});
  }
  if (url.pathname === "/admin/issues" && request.method === "GET") {
    const snapshot = await db.prepare("SELECT checked,items FROM issue_inbox WHERE id=1").first();
    const reviews = await db.prepare("SELECT item,revision FROM issue_reviews").all();
    return Response.json({checked:snapshot?.checked, items:snapshot ? JSON.parse(snapshot.items) : [],
      reviews:Object.fromEntries(reviews.results.map(r => [r.item,r.revision]))});
  }
  if (url.pathname === "/admin/issues/review" && request.method === "POST") {
    const {id, revision} = await body(request);
    if (typeof id !== "string" || !/^(g|n|p):[\w.:#/-]{1,140}$/.test(id) ||
        typeof revision !== "string" || revision.length > 512) throw new HttpError(400, "Invalid review.");
    if (revision) await db.prepare("INSERT OR REPLACE INTO issue_reviews VALUES(?,?)").bind(id,revision).run();
    else await db.prepare("DELETE FROM issue_reviews WHERE item=?").bind(id).run();
    return Response.json({ok:true});
  }
  if (url.pathname === "/admin/bugs" && request.method === "GET") {
    const row = await db.prepare("SELECT checked, counts FROM nexus_bugs WHERE id=1").first();
    return Response.json(row ? { checked: row.checked, counts: JSON.parse(row.counts) } : null);
  }
  if (url.pathname === "/admin/maintenance/verify" && request.method === "POST") {
    return verifyListing(env, await body(request));
  }
  if (url.pathname === "/admin/trends" && request.method === "GET") return trends(env);
  if (url.pathname === "/admin/maintenance") {
    return maintenance(env, request.method);
  }
  const feedback = url.pathname.match(/^\/admin\/feedback\/(.+)$/)?.[1];
  if (validPage(feedback) && request.method === "GET") {
    const notes = await env.DB.prepare(`SELECT version,build,status,note,updated FROM compatibility
      WHERE page=? AND note!='' ORDER BY updated DESC LIMIT 100`).bind(feedback).all();
    return Response.json(notes.results);
  }
  if (request.method === "POST" && url.pathname === "/admin/library/steam") {
    const config = steamConfig(env);
    if (!config) throw new HttpError(503, "Steam is not configured.");
    const count = await syncSteam(db, config);
    if (!count) throw new HttpError(502, "Steam sync failed. The previous library is unchanged.");
    return Response.json({ ok: true, count });
  }
  if (request.method === "GET" && url.pathname === "/admin/library") {
    return Response.json(await readLibrary(db));
  }
  if (request.method === "GET" && url.pathname === "/admin/requests") {
    const { results } = await db.prepare(`SELECT id, name, store, store_key, resolution, anti_cheat AS antiCheat, problem, fixes, status, votes,
      created_at AS createdAt, screenshot IS NOT NULL AS screenshot
      FROM requests ORDER BY (status = 'Pending') DESC, id DESC`).all();
    const ownership = await lookupOwnership(db, results);
    return Response.json(results.map(({ store_key, ...row }, i) => ({
      ...row, screenshot: !!row.screenshot, ownership: ownership[i],
    })));
  }
  const route = url.pathname.match(/^\/admin\/requests\/([1-9]\d*)(\/screenshot)?$/);
  const missing = new HttpError(404, "Request not found.");
  if (!route) throw missing;
  const id = Number(route[1]);
  if (route[2]) {
    if (request.method !== "GET") throw missing;
    const row = await db.prepare("SELECT screenshot FROM requests WHERE id = ?").bind(id).first();
    if (!row?.screenshot) throw new HttpError(404, "Screenshot not found.");
    return getScreenshot(env, row.screenshot);
  }

  let removed;
  if (request.method === "DELETE") {
    removed = await db.prepare("DELETE FROM requests WHERE id = ? RETURNING screenshot").bind(id).first();
    if (!removed) throw missing;
  } else if (request.method === "PATCH") {
    const { status, mergeInto } = await body(request);
    if (statuses.includes(status) && mergeInto === undefined) {
      const updated = await db.prepare("UPDATE requests SET status = ? WHERE id = ? RETURNING id").bind(status, id).first();
      if (!updated) throw missing;
      return Response.json({ ok: true });
    }
    if (status !== undefined || !Number.isSafeInteger(mergeInto) || mergeInto < 1 || mergeInto === id) {
      throw new HttpError(400, "Select a status or a different request to merge into.");
    }
    // Check the target inside the transaction before moving votes or retiring the source.
    const open = `EXISTS (SELECT id FROM requests WHERE id = ? AND ${acceptingVotes})`;
    const [, deleted] = await db.batch([
      db.prepare(`INSERT OR IGNORE INTO votes (request_id, voter)
        SELECT ?, voter FROM votes WHERE request_id = ? AND ${open}`).bind(mergeInto, id, mergeInto),
      db.prepare(`DELETE FROM requests WHERE id = ? AND ${open} RETURNING screenshot`).bind(id, mergeInto),
    ]);
    removed = deleted.results[0];
    if (!removed) throw new HttpError(409, "Choose an existing, open merge target.");
  } else {
    throw missing;
  }
  await deleteScreenshot(env, removed.screenshot);
  return Response.json({ ok: true });
}

const rememberedLifetime = 30 * 86400;
function sessionCookie(name, value) {
  return "__Host-uwf-" + name + "=" + value + "; Path=/; Secure; HttpOnly; SameSite=None; Partitioned; Max-Age=" +
    (value ? rememberedLifetime : 0);
}

async function rememberedOwner(request, db) {
  const match = /(?:^|;\s*)__Host-uwf-owner=([a-f0-9]{64})(?:;|$)/.exec(request.headers.get("Cookie") || "");
  if (!match) return null;
  return db.prepare("SELECT account_digest AS digest, voter FROM owner_sessions WHERE digest=? AND expires>unixepoch()")
    .bind(await hash(match[1])).first();
}

async function revoke(db, digest) {
  await db.batch([
    db.prepare("DELETE FROM account_sessions WHERE digest=?").bind(digest),
    db.prepare("DELETE FROM owner_sessions WHERE account_digest=?").bind(digest),
    db.prepare("DELETE FROM site_sessions WHERE account_digest=?").bind(digest),
  ]);
}

async function accountRoute(request, env, path) {
  if (request.headers.get("Origin") !== env.SITE_ORIGIN) throw new HttpError(403, "Origin not allowed.");
  if (request.method === "POST" && path === "/account/login") {
    const data = await body(request);
    await limitChanges(request, env, "login", "signin");
    const siteCookie = data.rememberSite === true ? (crypto.randomUUID() + crypto.randomUUID()).replaceAll("-", "") : "";
    const result = await signIn(env, data, siteCookie, rememberedLifetime);
    const prior = await rememberedOwner(request, env.DB);
    const previousSite = await siteSession(request, env.DB);
    if (previousSite) await revoke(env.DB, previousSite.digest);
    if (siteCookie) {
      if (prior) await revoke(env.DB, prior.digest);
      const response = Response.json(result);
      response.headers.append("Set-Cookie", sessionCookie("site", siteCookie));
      if (prior) response.headers.append("Set-Cookie", sessionCookie("owner", ""));
      return response;
    }
    if (prior && result.account.manager && data.rememberDashboard !== true) return Response.json(result);
    if (prior) await revoke(env.DB, prior.digest);
    let cookie = "";
    if (result.account.manager && data.rememberDashboard === true) {
      cookie = (crypto.randomUUID() + crypto.randomUUID()).replaceAll("-", "");
      await env.DB.prepare(`INSERT INTO owner_sessions (digest, account_digest, voter, expires)
        SELECT ?, digest, voter, unixepoch()+? FROM account_sessions WHERE digest=?`)
        .bind(await hash(cookie), rememberedLifetime, await hash(result.token)).run();
    }
    return Response.json(result, { headers: { "Set-Cookie": sessionCookie("owner", cookie) } });
  }
  const page = path.match(/^\/account\/reactions\/(.+)$/)?.[1];
  if (validPage(page) && (request.method === "GET" || request.method === "POST")) {
    if (page.startsWith("mod:")) return reactions(request, env, page, await authenticate(request, env));
    if (request.method === "POST") await limitChanges(request, env, "reaction", "github");
    return githubReactions(request, env, page, request.method === "POST" ? await body(request) : null);
  }
  const dashboard = path.startsWith("/account/manage/");
  const logout = path === "/account/logout" && request.method === "POST";
  const remembered = dashboard || logout ? await siteSession(request, env.DB) || await rememberedOwner(request, env.DB) : null;
  if (path === "/account/manage/session" && request.method === "GET") {
    return Response.json({ remembered: !!remembered && await isOwner(remembered.voter) });
  }
  const session = remembered && !request.headers.has("Authorization") ? remembered : await authenticate(request, env);
  if (path === "/account/library") {
    if (request.method === "GET") return libraryData(env.DB,session.voter);
    if (request.method === "POST") {
      const data = await body(request,false,65536);
      await limitChanges(request,env,["view","recent"].includes(data.action) ? "browsing" : "account",session.voter);
      return changeLibrary(env,session.voter,data,checkPage);
    }
  }
  if (path === "/account/collections") {
    if (request.method === "GET") return collectionList(env,session);
    if (request.method === "POST") {
      await limitChanges(request,env,"account",session.voter);
      return changeCollection(env,session,await body(request,false,16384));
    }
  }
  if (path === "/account/game" && request.method === "POST") {
    await limitChanges(request,env,"account",session.voter);
    return followHub(env,session.voter,await body(request));
  }
  if (path === "/account/feed" && request.method === "GET") return updateFeed(env,session.voter);
  if (path === "/account/feed/read" && request.method === "POST") {
    await limitChanges(request,env,"account",session.voter);
    const {items} = await body(request,false,65536);
    if (!Array.isArray(items) || !items.length || items.length > 500 ||
        items.some(item => !(validPage(item?.page) || /^collection:[a-f0-9-]{36}$/.test(item?.page)) || !Number.isSafeInteger(item.at) || item.at < 0 ||
          item.at > Date.now()+60000)) throw new HttpError(400,"Invalid update.");
    const watched = await hubPages(env,session.voter);
    await env.DB.prepare(`INSERT INTO feed_reads(voter,page,seen)
      SELECT ?1, json_extract(value,'$.page'), json_extract(value,'$.at') FROM json_each(?2)
      WHERE json_extract(value,'$.page') IN (
        SELECT page FROM account_saves WHERE voter=?1 UNION SELECT page FROM account_follows WHERE voter=?1
        UNION SELECT 'collection:' || collection FROM collection_members WHERE voter=?1 AND followed IS NOT NULL
        UNION SELECT value FROM json_each(?3))
      ON CONFLICT(voter,page) DO UPDATE SET seen=max(feed_reads.seen,excluded.seen)`)
      .bind(session.voter,JSON.stringify(items),JSON.stringify([...watched.keys()])).run();
    return Response.json({ok:true});
  }
  const listing = path.match(/^\/account\/compatibility\/(.+)$/)?.[1];
  if (validPage(listing) && ["GET","POST"].includes(request.method)) {
    if (request.method === "POST") await limitChanges(request, env, "account", session.voter);
    return compatibility(env, listing, session.voter, request.method === "POST" ? await body(request) : undefined);
  }
  if (path.startsWith("/account/manage/")) {
    if (!await isOwner(session.voter) || request.method === "PUT") throw new HttpError(403, "Owner access required.");
    return moderate(request, env, { pathname: "/admin/" + path.slice("/account/manage/".length) }, true);
  }
  if (request.method === "GET" && path === "/account") {
    return Response.json({ account: await accountData(env.DB, session) });
  }
  if (request.method === "POST" && path === "/account/preferences") {
    await limitChanges(request, env, "account", session.voter);
    const { login, display, initial } = await body(request);
    if (login !== session.login) throw new HttpError(409, "Account changed.");
    const { language, size, contrast, motion, underline } = display || {};
    if (!["auto","en","de","es","fr","pt","ru","zh","ja","ko","pl"].includes(language) ||
        ![100,115,130,150].includes(size) || Object.keys(display).length !== 5 ||
        ![contrast, motion, underline, initial].every(value => typeof value === "boolean")) {
      throw new HttpError(400, "Invalid display preferences.");
    }
    // A first visit from another device must never overwrite an existing preference.
    const result = await env.DB.prepare(`INSERT INTO account_preferences (voter, display) VALUES (?, ?)
      ON CONFLICT(voter) DO UPDATE SET display = excluded.display WHERE ? = 0`)
      .bind(session.voter, JSON.stringify(display), Number(initial)).run();
    const saved = result.meta.changes ? display : JSON.parse(await env.DB.prepare(
      "SELECT display FROM account_preferences WHERE voter = ?").bind(session.voter).first("display"));
    return Response.json({ display: saved });
  }
  if (logout) {
    await revoke(env.DB, session.digest);
    if (remembered && remembered.digest !== session.digest) await revoke(env.DB, remembered.digest);
    const response = Response.json({ ok: true });
    for (const name of ["site", "owner"]) response.headers.append("Set-Cookie", sessionCookie(name, ""));
    return response;
  }
  if (request.method === "POST" && (path === "/account/save" || path === "/account/follow")) {
    await limitChanges(request, env, "account", session.voter);
    await changeGame(env, session.voter, path.slice("/account/".length), await body(request), checkPage, hubPages);
    return Response.json({ ok: true });
  }
  throw new HttpError(404, "Not found.");
}

async function route(request, env, url, ctx) {
  if (url.pathname === "/search-count" && request.method === "POST") {
    if (request.headers.get("Origin") !== env.SITE_ORIGIN || url.search ||
        request.headers.has("Authorization") || request.headers.has("Cookie"))
      throw new HttpError(403,"Anonymous site counts only.");
    const data = await body(request,false,80);
    if (Object.keys(data).length !== 2 || typeof data.empty !== "boolean" ||
        !["en","de","es","fr","pt","ru","zh","ja","ko","pl"].includes(data.language))
      throw new HttpError(400,"Invalid search count.");
    await env.DB.prepare(`INSERT INTO search_counts VALUES(unixepoch()/86400,?,1,?)
      ON CONFLICT(day,language) DO UPDATE SET searches=searches+1,empty=empty+excluded.empty`)
      .bind(data.language,Number(data.empty)).run();
    return Response.json({ok:true});
  }
  if (url.pathname === "/compatibility" && request.method === "GET") return compatibilityIndex(env);
  if (url.pathname === "/shared" && request.method === "POST") return sharedCollection(env,await body(request));
  if (url.pathname === "/collections" && request.method === "GET") return collectionList(env);
  if (url.pathname === "/discord/interactions" && request.method === "POST") {
    return handleInteraction(request, env, await readBody(request, 65_536));
  }
  if (url.pathname.startsWith("/admin/")) return moderate(request, env, url);
  const listing = url.pathname.match(/^\/compatibility\/(.+)$/)?.[1];
  if (validPage(listing) && request.method === "GET") return compatibility(env, listing);
  if (url.pathname === "/account" || url.pathname.startsWith("/account/")) {
    return accountRoute(request, env, url.pathname);
  }
  if (url.pathname === "/requests") {
    if (request.method === "GET") {
      const { results } = await env.DB.prepare(`SELECT id, name, votes, status FROM requests
        WHERE status NOT IN ('Pending', 'Closed') ORDER BY votes DESC, id`).all();
      return Response.json({ requests: results, uploads: false });
    }
    if (request.method === "POST") return submit(request, env, ctx);
  }
  const match = url.pathname.match(/^\/requests\/([1-9]\d*)\/vote$/);
  if (match && request.method === "POST") return vote(request, env, Number(match[1]));
  if (url.pathname === "/reactions" && request.method === "GET") {
    const { results } = await env.DB.prepare("SELECT page, reaction, total FROM reaction_counts WHERE total > 0").all();
    const games = Object.create(null);
    for (const { page, reaction, total } of results) (games[page] ??= {})[reaction] = total;
    return Response.json({ games });
  }
  const page = url.pathname.match(/^\/reactions\/(.+)$/)?.[1];
  if (validPage(page) && (request.method === "GET" || request.method === "POST")) return reactions(request, env, page);
  throw new HttpError(404, "Not found.");
}

export default {
  async scheduled(_event, env) {
    await env.DB.prepare("DELETE FROM site_sessions WHERE expires <= unixepoch()").run();
    await env.DB.prepare("DELETE FROM owner_sessions WHERE expires <= unixepoch()").run();
    await env.DB.prepare("DELETE FROM account_sessions WHERE expires <= unixepoch()").run();
    await env.DB.prepare("DELETE FROM search_counts WHERE day <= unixepoch()/86400-30").run();
    const config = steamConfig(env);
    const [steam, metrics] = await Promise.allSettled([config && syncSteam(env.DB, config), captureMetrics(env,true)]);
    if (metrics.status === "rejected") throw metrics.reason;
    if (steam.status === "rejected" || !steam.value) throw new Error("Steam library sync failed.");
  },

  async fetch(request, env, ctx) {
    const url = new URL(request.url);
    const origin = request.headers.get("Origin");
    const publicSite = !url.pathname.startsWith("/admin/") && origin === env.SITE_ORIGIN;
    const publicIndex = url.pathname === "/compatibility" && ["GET","OPTIONS"].includes(request.method);
    if (origin && origin !== url.origin && !publicSite && !publicIndex) {
      return Response.json({ error: "Origin not allowed." }, { status: 403 });
    }
    let response;
    try {
      response = request.method === "OPTIONS" ? new Response(null, { status: 204 }) : await route(request, env, url, ctx);
    } catch (error) {
      if (/UNIQUE constraint failed: requests\.(name_key|store_key)/.test(error.message)) error = duplicate();
      if (error instanceof HttpError || error instanceof ScreenshotError || error instanceof AccountError) {
        response = Response.json({ error: error.message }, { status: error.status });
      } else {
        response = Response.json({ error: "Requests are temporarily unavailable. Try again later." }, { status: 503 });
      }
    }
    response.headers.set("Cache-Control", "private, no-store");
    response.headers.set("X-Content-Type-Options", "nosniff");
    response.headers.set("Vary", "Origin");
    if (publicIndex) {
      response.headers.set("Access-Control-Allow-Origin","*");
      response.headers.set("Access-Control-Allow-Methods","GET, OPTIONS");
      if (response.status === 200) response.headers.set("Cache-Control","public, max-age=60");
    } else if (publicSite) {
      response.headers.set("Access-Control-Allow-Origin", origin);
      response.headers.set("Access-Control-Allow-Methods", url.pathname.startsWith("/account/manage/")
        ? "GET, POST, PATCH, DELETE, OPTIONS" : "GET, POST, OPTIONS");
      const authorized = /^\/(account(?:\/.*)?|requests(?:\/[1-9]\d*\/vote)?)$/.test(url.pathname);
      if (authorized) response.headers.set("Access-Control-Allow-Credentials", "true");
      response.headers.set("Access-Control-Allow-Headers", authorized ? "Content-Type, Authorization" : "Content-Type");
    }
    return response;
  },
};
