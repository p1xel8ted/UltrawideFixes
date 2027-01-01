const sessionSeconds = 8 * 60 * 60;
const utf8 = new TextEncoder();

export class AccountError extends Error {
  constructor(status, message) {
    super(message);
    this.status = status;
  }
}

export async function hash(value) {
  const bytes = await crypto.subtle.digest("SHA-256", utf8.encode(value));
  return btoa(String.fromCharCode(...new Uint8Array(bytes)));
}

async function settings(env) {
  const unavailable = new AccountError(503, "GitHub sign-in is unavailable.");
  try {
    const { clientId, clientSecret, encryptionKey } = JSON.parse(env.GITHUB_LOGIN);
    const raw = Uint8Array.from(atob(encryptionKey), c => c.charCodeAt(0));
    if (!clientId || !clientSecret || raw.length !== 32) throw unavailable;
    const key = await crypto.subtle.importKey("raw", raw, "AES-GCM", false, ["encrypt", "decrypt"]);
    return { clientId, clientSecret, key };
  } catch {
    throw unavailable;
  }
}

async function githubUser(env, { code, verifier }, { clientId, clientSecret }) {
  if (typeof code !== "string" || !/^[!-~]{1,512}$/.test(code) ||
      typeof verifier !== "string" || !/^[A-Za-z0-9._~-]{43,128}$/.test(verifier)) {
    throw new AccountError(400, "Sign in with GitHub again.");
  }
  const headers = { Accept: "application/json", "User-Agent": "UltrawideFixes" };
  const options = { redirect: "manual", signal: AbortSignal.timeout(10000) };
  const exchange = await fetch("https://github.com/login/oauth/access_token", {
    ...options, method: "POST", headers,
    body: new URLSearchParams({
      client_id: clientId, client_secret: clientSecret, code, code_verifier: verifier,
      redirect_uri: env.SITE_ORIGIN + "/",
    }),
  });
  if (!exchange.ok) throw new AccountError(502, "GitHub sign-in is unavailable. Try again later.");
  const { access_token: token, expires_in, refresh_token: refresh } = await exchange.json();
  const lifetime = expires_in ?? sessionSeconds;
  if (typeof token !== "string" || !token || !Number.isSafeInteger(lifetime) || lifetime <= 0) {
    throw new AccountError(401, "GitHub could not confirm your sign-in. Please try again.");
  }
  const expires = Math.floor(Date.now() / 1000) + Math.min(lifetime, sessionSeconds);

  // Take identity only from the authenticated GitHub profile.
  const profile = await fetch("https://api.github.com/user", {
    ...options, headers: { ...headers, Authorization: "Bearer " + token },
  });
  if (!profile.ok) throw new AccountError(502, "GitHub could not load your profile. Please try again.");
  const { id, login } = await profile.json();
  if (!Number.isSafeInteger(id) || id <= 0 || typeof login !== "string" || !login || login.length > 100) {
    throw new AccountError(502, "GitHub returned an incomplete profile.");
  }
  return { login, voter: await hash("github/" + id), token, expires, refresh, lifetime: expires_in };
}

// GitHub's numeric account ID survives renames. Never use a submitted login as authority.
export async function isOwner(voter) {
  return voter === await hash("github/10510767");
}

export async function accountData(db, { voter, login }) {
  const [saved, following, votes, requests, preferences, hubs, views, collections] = await db.batch([
    db.prepare("SELECT page FROM account_saves WHERE voter = ? ORDER BY page").bind(voter),
    db.prepare("SELECT page, updated FROM account_follows WHERE voter = ?").bind(voter),
    db.prepare("SELECT request_id FROM votes WHERE voter = ? ORDER BY request_id").bind(voter),
    db.prepare("SELECT id, name, status FROM requests WHERE owner = ? ORDER BY id DESC").bind(voter),
    db.prepare("SELECT display FROM account_preferences WHERE voter = ?").bind(voter),
    db.prepare("SELECT hub,name FROM game_follows WHERE voter=? ORDER BY name").bind(voter),
    db.prepare("SELECT section,settings FROM library_views WHERE voter=?").bind(voter),
    db.prepare("SELECT ref FROM saved_collections WHERE voter=?").bind(voter),
  ]);
  return {
    login,
    ...(hubs.results.length ? {games:Object.fromEntries(hubs.results.map(r => [r.hub,r.name]))} : {}),
    ...(await isOwner(voter) ? { manager: true } : {}),
    saved: saved.results.map(row => row.page),
    ...(views.results.length ? {views:Object.fromEntries(views.results.map(r=>[r.section,JSON.parse(r.settings)]))} : {}),
    ...(collections.results.length ? {collections:collections.results.map(r=>r.ref)} : {}),
    following: Object.fromEntries(following.results.map(row => [row.page, row.updated])),
    votes: votes.results.map(row => row.request_id),
    requests: requests.results,
    ...(preferences.results.length ? { display: JSON.parse(preferences.results[0].display) } : {}),
  };
}

async function seal(key, digest, value) {
  // Prefix the sealed token with its random 96-bit IV. Bind it to this one site session.
  const iv = crypto.getRandomValues(new Uint8Array(12));
  const encrypted = await crypto.subtle.encrypt({
    name: "AES-GCM", iv, additionalData: utf8.encode(digest),
  }, key, utf8.encode(value));
  const sealed = new Uint8Array(iv.length + encrypted.byteLength);
  sealed.set(iv);
  sealed.set(new Uint8Array(encrypted), iv.length);
  return sealed.buffer;
}

export async function signIn(env, data, cookie, maxAge) {
  const config = await settings(env);
  const { voter, login, token: github, expires, refresh, lifetime } = await githubUser(env, data, config);
  const bytes = crypto.getRandomValues(new Uint8Array(32));
  const token = Array.from(bytes, byte => byte.toString(16).padStart(2, "0")).join("");
  const digest = await hash(token);
  const writes = [
    env.DB.prepare("DELETE FROM account_sessions WHERE expires <= unixepoch()"),
    env.DB.prepare("INSERT INTO account_sessions (digest, voter, login, github, expires) VALUES (?, ?, ?, ?, ?)")
      .bind(digest, voter, login, await seal(config.key, digest, github), expires),
  ];
  if (cookie) {
    const credentials = await seal(config.key, "site/" + digest, JSON.stringify({ github, refresh }));
    writes.push(env.DB.prepare(`INSERT INTO site_sessions
      (digest,account_digest,voter,login,github,github_expires,expires)
      VALUES(?,?,?,?,?,unixepoch()+?,unixepoch()+?)`)
      .bind(await hash(cookie), digest, voter, login, credentials, Math.min(lifetime ?? maxAge, maxAge), maxAge));
  }
  await env.DB.batch(writes);
  return { token, account: await accountData(env.DB, { voter, login }) };
}

export async function siteSession(request, db) {
  const cookie = /(?:^|;\s*)__Host-uwf-site=([a-f0-9]{64})(?:;|$)/.exec(request.headers.get("Cookie") || "");
  if (!cookie) return null;
  return db.prepare(`SELECT account_digest AS digest, voter, login FROM site_sessions
    WHERE digest = ? AND expires > unixepoch()`).bind(await hash(cookie[1])).first();
}

export async function authenticate(request, env) {
  if (request.headers.get("Origin") !== env.SITE_ORIGIN) throw new AccountError(403, "Origin not allowed.");
  if (request.headers.get("Authorization") === "Session") {
    const site = await siteSession(request, env.DB);
    if (!site) throw new AccountError(401, "Your site login expired. Sign in again.");
    return site;
  }
  const bearer = /^Bearer ([0-9a-f]{64})$/.exec(request.headers.get("Authorization") || "");
  const session = bearer && await env.DB.prepare(`SELECT digest, voter, login, github FROM account_sessions
    WHERE digest = ? AND expires > unixepoch()`).bind(await hash(bearer[1])).first();
  if (!session) throw new AccountError(401, "Please sign in with GitHub again.");
  return session;
}

async function unseal(key, digest, github) {
  const sealed = new Uint8Array(github);
  try {
    const plain = await crypto.subtle.decrypt({
      name: "AES-GCM", iv: sealed.subarray(0, 12), additionalData: utf8.encode(digest),
    }, key, sealed.subarray(12));
    return new TextDecoder().decode(plain);
  } catch {
    throw new AccountError(401, "Please sign in with GitHub again.");
  }
}

// GitHub rotates refresh tokens. Only one request may exchange a given token.
async function releaseToken(db, digest, config) {
  const label = "site/" + digest;
  const reconnect = new AccountError(428, "Reconnect GitHub to react to this release.");
  const unavailable = new AccountError(503, "GitHub renewal is unavailable. Try again shortly.");
  for (let attempt = 0; attempt < 12; attempt++) {
    const row = await db.prepare(`SELECT github, github_expires, unixepoch() AS now FROM site_sessions
      WHERE account_digest=? AND expires>unixepoch()`).bind(digest).first();
    if (!row) throw reconnect;
    const { github, refresh } = JSON.parse(await unseal(config.key, label, row.github));
    if (row.github_expires > row.now) return github;
    if (!refresh) throw reconnect;
    const lock = await db.prepare(`UPDATE site_sessions SET refreshing_until=unixepoch()+20
      WHERE account_digest=? AND github_expires=? AND refreshing_until<=unixepoch()
      AND expires>unixepoch() RETURNING refreshing_until`).bind(digest, row.github_expires).first();
    if (!lock) {
      await new Promise(resolve => setTimeout(resolve, 250));
      continue;
    }
    const response = await fetch("https://github.com/login/oauth/access_token", {
      method:"POST", redirect:"manual", signal:AbortSignal.timeout(10000),
      headers:{Accept:"application/json", "User-Agent":"UltrawideFixes"},
      body:new URLSearchParams({client_id:config.clientId, client_secret:config.clientSecret,
        grant_type:"refresh_token", refresh_token:refresh}),
    });
    if (!response.ok) throw unavailable;
    const next = await response.json();
    if (next.error === "bad_refresh_token" || next.error === "invalid_grant") {
      await db.prepare("UPDATE site_sessions SET github=? WHERE account_digest=? AND refreshing_until=?")
        .bind(await seal(config.key, label, "{}"), digest, lock.refreshing_until).run();
      throw reconnect;
    }
    if (!next.access_token || !next.refresh_token || !Number.isSafeInteger(next.expires_in) || next.expires_in <= 0)
      throw unavailable;
    const sealed = await seal(config.key, label, JSON.stringify({ github:next.access_token, refresh:next.refresh_token }));
    const saved = await db.prepare(`UPDATE site_sessions SET github=?, github_expires=unixepoch()+?, refreshing_until=0
      WHERE account_digest=? AND refreshing_until=? AND expires>unixepoch() RETURNING 1`)
      .bind(sealed, next.expires_in, digest, lock.refreshing_until).first();
    if (!saved) throw reconnect;
    return next.access_token;
  }
  throw unavailable;
}

export async function githubSession(request, env) {
  const { digest, login, github, voter } = await authenticate(request, env);
  const config = await settings(env);
  const token = github ? await unseal(config.key, digest, github) : await releaseToken(env.DB, digest, config);
  return { login, voter, token };
}

export function validPage(page) {
  return typeof page === "string" && page.length <= 128 &&
    /^(?:[A-Za-z0-9][A-Za-z0-9._-]*|mod:[a-z0-9-]+\/[1-9]\d*)$/.test(page);
}

export async function changeGame(env, voter, action, { page, active, updated }, checkPage, hubPages) {
  if (!validPage(page) || typeof active !== "boolean") {
    throw new AccountError(400, "Choose a valid game or mod and action.");
  }
  const db = env.DB;
  if (!active) {
    // Allow removal even after a game or mod has left the catalog.
    const remove = action === "save"
      ? "DELETE FROM account_saves WHERE voter = ? AND page = ?"
      : "DELETE FROM account_follows WHERE voter = ? AND page = ?";
    const watched = await hubPages(env,voter);
    await db.batch([
      db.prepare(remove).bind(voter, page),
      db.prepare(`DELETE FROM feed_reads WHERE voter=?1 AND page=?2 AND ?3=0
        AND NOT EXISTS (SELECT 1 FROM account_saves WHERE voter=?1 AND page=?2)
        AND NOT EXISTS (SELECT 1 FROM account_follows WHERE voter=?1 AND page=?2)`).bind(voter,page,Number(watched.has(page)))
    ]);
    return;
  }
  await checkPage(env, page);
  if (action === "save") {
    await db.prepare("INSERT OR IGNORE INTO account_saves (voter, page, added) VALUES (?, ?, unixepoch())").bind(voter, page).run();
    return;
  }
  if (typeof updated !== "string" || !/^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d{3})?Z$/.test(updated) ||
      !Number.isFinite(Date.parse(updated)) ||
      new Date(updated).toISOString().replace(".000Z", "Z") !== updated.replace(".000Z", "Z")) {
    throw new AccountError(400, "Choose a valid update date.");
  }
  await db.prepare(`INSERT INTO account_follows (voter, page, updated) VALUES (?, ?, ?)
    ON CONFLICT(voter, page) DO UPDATE SET updated = excluded.updated`).bind(voter, page, updated).run();
}
