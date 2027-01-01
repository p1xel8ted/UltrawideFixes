import { AccountError, githubSession, hash } from "./account.js";

const repository = "https://api.github.com/repos/p1xel8ted/UltrawideFixes";
const choices = ["+1", "heart", "hooray", "rocket"];
const supported = new Set([...choices, "eyes", "laugh", "confused", "-1"]);
const validID = id => Number.isSafeInteger(id) && id > 0;
let releases;

// Only a published game page can choose a release. Shared games use the same GitHub ID.
async function releaseFor(origin, page) {
  if (releases?.origin !== origin || releases.expires <= Date.now()) {
    const url = new URL("/UltrawideFixes/reaction-releases.json", origin);
    try {
      const response = await fetch(url, { redirect: "manual", signal: AbortSignal.timeout(5000) });
      const ids = response.ok && await response.json();
      if (!ids || typeof ids !== "object" || Array.isArray(ids) ||
          !Object.keys(ids).length || !Object.values(ids).every(validID)) throw new Error();
      releases = { origin, ids, expires: Date.now() + 300_000 };
    } catch {
      throw new AccountError(503, "Couldn’t check the GitHub release. Try again later.");
    }
  }
  if (!Object.hasOwn(releases.ids, page)) throw new AccountError(404, "Game not found.");
  return releases.ids[page];
}

async function github(url, token, method = "GET", content) {
  const headers = {
    Accept: "application/vnd.github+json",
    Authorization: "Bearer " + token,
    "User-Agent": "UltrawideFixes",
    "X-GitHub-Api-Version": "2026-03-10",
  };
  if (content) headers["Content-Type"] = "application/json";
  const response = await fetch(url, {
    method, headers, redirect: "manual", signal: AbortSignal.timeout(8000),
    body: content ? JSON.stringify({ content }) : undefined,
  });
  if (response.status === 401) throw new AccountError(401, "Please sign in with GitHub again.");
  if (response.status === 429 || response.headers.has("Retry-After") ||
      (response.status === 403 && response.headers.get("X-RateLimit-Remaining") === "0")) {
    throw new AccountError(429, "GitHub’s rate limit was reached. Try again later.");
  }
  if (response.status === 403) throw new AccountError(403, "GitHub did not allow that reaction.");
  if (response.status === 404) throw new AccountError(404, "GitHub could not find that release or reaction.");
  if (!response.ok) throw new AccountError(502, "GitHub reactions are unavailable. Try again later.");
  return response;
}

export async function githubReactions(request, env, page, data) {
  const session = await githubSession(request, env);
  const result = await releaseReactions(env.SITE_ORIGIN, page, session, request.method === "POST" ? data : null);
  if (result.selected.length) {
    await env.DB.prepare("INSERT OR REPLACE INTO fix_selections(voter,page,selected) VALUES(?,?,?)")
      .bind(session.voter,page,JSON.stringify(result.selected)).run();
  } else {
    await env.DB.prepare("DELETE FROM fix_selections WHERE voter=? AND page=?").bind(session.voter,page).run();
  }
  return Response.json(result);
}

export async function releaseReactions(origin, page, { voter, token }, data) {
  if (typeof page !== "string" || !/^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$/.test(page)) {
    throw new AccountError(400, "Choose a valid game.");
  }
  if (data !== null && (!choices.includes(data?.reaction) || typeof data.active !== "boolean")) {
    throw new AccountError(400, "Choose a valid reaction.");
  }
  const release = await releaseFor(origin, page);
  const url = `${repository}/releases/${release}/reactions`;
  const counts = {};
  const mine = new Map();
  const seen = new Set();
  try {
    for (let n = 1; ; n++) {
      const response = await github(`${url}?per_page=100&page=${n}`, token);
      const rows = await response.json();
      if (!Array.isArray(rows)) throw new Error();
      for (const { id, content, user } of rows) {
        if (!validID(id) || seen.has(id) || !supported.has(content)) continue;
        seen.add(id);
        counts[content] = (counts[content] || 0) + 1;
        // Never accept a reaction ID from the caller. A username can change or be reused.
        if (validID(user?.id) && await hash("github/" + user.id) === voter) mine.set(content, id);
      }
      if (!response.headers.get("Link")?.includes('rel="next"')) break;
    }
    if (data && data.active !== mine.has(data.reaction)) {
      const key = data.reaction;
      if (data.active) {
        await github(url, token, "POST", key);
        counts[key] = (counts[key] || 0) + 1;
        mine.set(key, true);
      } else {
        await github(url + "/" + mine.get(key), token, "DELETE");
        if (--counts[key] === 0) delete counts[key];
        mine.delete(key);
      }
    }
    return { counts, selected: [...mine.keys()] };
  } catch (error) {
    if (error instanceof AccountError) throw error;
    throw new AccountError(502, "Couldn’t load GitHub reactions. Try again later.");
  }
}
