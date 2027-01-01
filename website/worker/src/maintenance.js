import { AccountError } from "./account.js";
import { dependencyPaths } from "./dependencies.js";

const day = 86400;

export function snapshotMetrics(rows, issues, at) {
  const pages = Object.create(null);
  for (const row of rows) {
    const totals = {working:0, partial:0, broken:0};
    for (const entry of row.feedback || []) {
      if (entry.current && Object.hasOwn(totals,entry.status)) totals[entry.status] += entry.total;
    }
    pages[row.page] = {downloads:row.downloads, approximate:row.approximate, ...totals,
      version:row.current?.version, build:row.current?.build, checked:row.verified?.checked};
  }
  const active = ["new","investigating","needs_more_info","known_issue"];
  const states = issues && Object.fromEntries(JSON.parse(issues.items).map(item =>
    [item.id, item.state ? item.state === "open" : active.includes(item.status)]));
  return {at, pages, states, synced:issues?.checked};
}

export async function captureMetrics(env, refresh = false) {
  const at = Math.floor(Date.now()/1000), date = Math.floor(at/day);
  if (!refresh && await env.DB.prepare("SELECT day FROM daily_metrics WHERE day=?").bind(date).first()) return;
  const [response, issues] = await Promise.all([maintenance(env,"GET"),
    env.DB.prepare("SELECT checked,items FROM issue_inbox WHERE id=1").first()]);
  const snapshot = snapshotMetrics(await response.json(),issues,at);
  if (!Object.keys(snapshot.pages).length) throw new AccountError(502,"Empty catalogue.");
  await env.DB.batch([
    env.DB.prepare("INSERT OR REPLACE INTO daily_metrics(day,snapshot) VALUES(?,?)").bind(date,JSON.stringify(snapshot)),
    env.DB.prepare("DELETE FROM daily_metrics WHERE day < ?").bind(date-92),
  ]);
}

export function compareMetrics(now, before) {
  const result = {at:now.at, start:before?.at, synced:now.synced, pages:[], checks:0};
  if (now.states) {
    result.open = Object.values(now.states).filter(Boolean).length;
    if (before?.states) {
      result.opened = result.reopened = result.closed = 0;
      for (const [id,open] of Object.entries(now.states)) {
        const previous = before.states[id];
        if (open && previous === undefined) result.opened++;
        if (open && previous === false) result.reopened++;
        if (!open && previous === true) result.closed++;
      }
    }
  }
  for (const [page,item] of Object.entries(now.pages)) {
    const old = before?.pages[page];
    const comparable = old && item.version === old.version && item.build === old.build;
    if (before && item.checked > before.at && item.checked <= now.at) result.checks++;
    const downloads = Number.isFinite(item.downloads) && Number.isFinite(old?.downloads) &&
      item.downloads >= old.downloads ? item.downloads-old.downloads : undefined;
    const reports = item.partial + item.broken;
    result.pages.push({page,downloads,approximate:item.approximate || old?.approximate,
      reports, working:item.working, delta:comparable ? reports-old.partial-old.broken : undefined,
      positive:comparable ? item.working-old.working : undefined});
  }
  return result;
}

export async function trends(env) {
  await captureMetrics(env);
  const date = Math.floor(Date.now()/1000/day);
  const {results} = await env.DB.prepare(`SELECT day,snapshot FROM daily_metrics WHERE day IN
    (?,(SELECT max(day) FROM daily_metrics WHERE day<=?),
       (SELECT max(day) FROM daily_metrics WHERE day<=?),
       (SELECT min(day) FROM daily_metrics)) ORDER BY day DESC`).bind(date,date-7,date-30).all();
  const history = results.map(row => ({day:row.day, ...JSON.parse(row.snapshot)}));
  const [latest] = history;
  const counts = await env.DB.prepare("SELECT * FROM search_counts WHERE day>?").bind(date-30).all();
  return Response.json([7,30].map(days => {
    const start = history.find(row => row.day <= latest.day-days) || history.at(-1);
    const searches = {};
    for (const row of counts.results) {
      if (row.day <= date-days) continue;
      const total = searches[row.language] ??= {searches:0,empty:0};
      total.searches += row.searches;
      total.empty += row.empty;
    }
    return {...compareMetrics(latest,start === latest ? undefined : start),searches,days};
  }));
}

async function read(env, name) {
  const url = new URL("/UltrawideFixes/" + name + ".json", env.SITE_ORIGIN);
  const response = await fetch(url, { redirect: "manual", signal: AbortSignal.timeout(10000) });
  if (!response.ok) throw new AccountError(502, "Could not load " + name + ".");
  return response.json();
}

function context(page, feed) {
  const versions = [...new Set((page.packages || []).map(p => p.version).filter(Boolean))].sort();
  const version = page.version || versions.join(" / ") || page.updated?.slice(0,10) || "";
  const build = String(feed?.builds?.[0]?.[1] ?? "");
  return { version, build };
}

let snapshot;
export async function catalog(env) {
  if (!snapshot || snapshot.origin !== env.SITE_ORIGIN || snapshot.until <= Date.now()) {
    const [registry, history] = await Promise.all([
      read(env, "project-registry"), read(env, "steam-history")
    ]);
    if (registry.schemaVersion !== 1) throw new AccountError(502, "Invalid project registry.");
    snapshot = { registry, history, until: Date.now() + 120000, origin: env.SITE_ORIGIN };
  }
  return snapshot;
}

// Public counts only. Older builds and private report details stay off the public feed.
export async function compatibilityIndex(env) {
  const {registry,history} = await catalog(env);
  const pages = Object.create(null);
  for (const [id,page] of Object.entries(registry.pages)) {
    const project = registry.projects[page.project];
    pages[id] = {...context(page,history[project.steam]), totals:{working:0,partial:0,broken:0}};
  }
  const rows = await env.DB.prepare(`SELECT page,version,build,status,count(*) AS total
    FROM compatibility GROUP BY page,version,build,status`).all();
  for (const row of rows.results) {
    const page = pages[row.page];
    if (page && page.version === row.version && page.build === row.build &&
        Object.hasOwn(page.totals,row.status)) page.totals[row.status] = row.total;
  }
  return Response.json({schemaVersion:1,pages});
}

export async function compatibility(env, id, voter, data) {
  const { registry, history } = await catalog(env);
  if (!Object.hasOwn(registry.pages, id)) throw new AccountError(404, "Unknown listing.");
  const page = registry.pages[id];
  const project = registry.projects[page.project];
  const { version, build } = context(page, history[project.steam]);
  const args = [id, version, build];
  const db = env.DB;
  const statements = [];
  if (data !== undefined) {
    if (!voter) throw new AccountError(401, "Sign in first.");
    if (data.version !== version || data.build !== build) throw new AccountError(409, "Listing changed.");
    if (data.status === "remove") {
      statements.push(db.prepare("DELETE FROM compatibility WHERE page=? AND version=? AND build=? AND voter=?")
        .bind(...args, voter));
    } else {
      if (!["working","partial","broken"].includes(data.status) || typeof data.note !== "string" ||
          data.note.length > 500 || data.note.includes("\0")) throw new AccountError(400, "Invalid report.");
      statements.push(db.prepare(`INSERT INTO compatibility VALUES (?,?,?,?,?,?,unixepoch())
        ON CONFLICT(page,version,build,voter) DO UPDATE SET
        status=excluded.status, note=excluded.note, updated=excluded.updated`)
        .bind(...args, voter, data.status, data.status === "working" ? "" : data.note.trim()));
    }
  }
  statements.push(db.prepare(`SELECT date(checked,'unixepoch') AS date,version,platform FROM public_checks
    WHERE page=? GROUP BY date,version,platform ORDER BY max(checked) DESC LIMIT 20`).bind(id));
  statements.push(db.prepare(`SELECT status, count(*) AS total FROM compatibility
    WHERE page=? AND version=? AND build=? GROUP BY status`).bind(...args));
  if (voter) statements.push(db.prepare(`SELECT status,note FROM compatibility
    WHERE page=? AND version=? AND build=? AND voter=?`).bind(...args, voter));
  const result = await db.batch(statements);
  const mine = voter ? result.pop().results[0] : undefined;
  const checks = result[result.length-2].results;
  return Response.json({ version, build, mine, ...(checks.length ? {checks} : {}),
    totals:Object.fromEntries(result.pop().results.map(row => [row.status,row.total])) });
}

// Match the game directory, including fixes without a Steam app ID.
function hubId(key, project) {
  return project.steam ? String(project.steam) : key.startsWith("fix:") ? key.slice(4) : null;
}

export async function followHub(env,voter,{hub,active}) {
  if (typeof hub !== "string" || !/^[a-zA-Z0-9_-]{1,128}$/.test(hub) || typeof active !== "boolean")
    throw new AccountError(400,"Invalid game.");
  const {registry} = await catalog(env);
  const projects = Object.entries(registry.projects).filter(([key,p]) => hubId(key,p) === hub).map(([,p]) => p);
  if (active) {
    if (!projects.length) throw new AccountError(404,"Unknown game.");
    await env.DB.prepare("INSERT OR IGNORE INTO game_follows VALUES(?,?,?,?)")
      .bind(voter,hub,projects[0].game || projects[0].name,Date.now()).run();
  } else {
    await env.DB.batch([
      env.DB.prepare("DELETE FROM game_follows WHERE voter=? AND hub=?").bind(voter,hub),
      env.DB.prepare(`DELETE FROM feed_reads WHERE voter=?1 AND page IN (SELECT value FROM json_each(?2))
        AND page NOT IN (SELECT page FROM account_saves WHERE voter=?1 UNION SELECT page FROM account_follows WHERE voter=?1)`)
        .bind(voter,JSON.stringify(projects.flatMap(p => p.pages)))
    ]);
  }
  return Response.json({ok:true});
}

export async function hubPages(env,voter) {
  const {results} = await env.DB.prepare("SELECT hub,added FROM game_follows WHERE voter=?").bind(voter).all();
  const hubs = new Map(results.map(r => [r.hub,r.added]));
  const pages = new Map();
  if (hubs.size) {
    const {registry} = await catalog(env);
    for (const [key,p] of Object.entries(registry.projects)) {
      const hub = hubId(key,p);
      if (hubs.has(hub)) for (const page of p.pages) pages.set(page,hubs.get(hub));
    }
  }
  return pages;
}

// The feed contains public project information and aggregate counts only.
// A read receipt covers exactly what was displayed, even if a new release arrives mid-click.
export async function updateFeed(env, voter) {
  const watched = await hubPages(env,voter);
  const pages = JSON.stringify([...watched.keys()]);
  const [projects, feedback] = await env.DB.batch([
    env.DB.prepare(`WITH watching AS (
        SELECT page FROM account_saves WHERE voter=?1 UNION SELECT page FROM account_follows WHERE voter=?1
        UNION SELECT value FROM json_each(?2)
      ) SELECT w.page,s.added,f.updated,r.seen FROM watching w
      LEFT JOIN account_saves s ON s.page=w.page AND s.voter=?1
      LEFT JOIN account_follows f ON f.page=w.page AND f.voter=?1
      LEFT JOIN feed_reads r ON r.page=w.page AND r.voter=?1`).bind(voter,pages),
    env.DB.prepare(`SELECT page,version,build,status,count(*) AS total,max(updated) AS latest FROM compatibility
      WHERE page IN (SELECT page FROM account_saves WHERE voter=?1 UNION SELECT page FROM account_follows WHERE voter=?1
        UNION SELECT value FROM json_each(?2))
      GROUP BY page,version,build,status`).bind(voter,pages)
  ]);
  const collections = await env.DB.prepare(`SELECT 'collection:' || c.id AS page,c.live,c.published,m.followed,r.seen
    FROM collection_members m JOIN collections c ON c.id=m.collection
    LEFT JOIN feed_reads r ON r.voter=m.voter AND r.page='collection:' || c.id
    WHERE m.voter=? AND m.followed IS NOT NULL AND c.live IS NOT NULL`).bind(voter).all();
  const items = collections.results.map(row => {
    const {title,game} = JSON.parse(row.live);
    return {page:row.page,name:title,game,following:true,at:row.published,updated:new Date(row.published).toISOString(),
      unread:row.published > Math.max(row.followed,row.seen || 0)};
  });
  if (!projects.results.length) return Response.json({items});
  const {registry,history} = await catalog(env);
  for (const row of projects.results) {
    const listing = registry.pages[row.page];
    if (!listing) continue;
    const project = registry.projects[listing.project];
    const {version, build} = context(listing,history[project.steam]);
    const released = Date.parse(listing.updated);
    const totals = {};
    let warning = 0;
    for (const entry of feedback.results) {
      if (entry.page !== row.page || entry.version !== version || entry.build !== build) continue;
      totals[entry.status] = entry.total;
      if (entry.status !== "working") warning = Math.max(warning,entry.latest * 1000);
    }
    const at = Math.max(released,warning);
    const baseline = Math.min(watched.get(row.page) ?? Infinity,
      row.updated ? Date.parse(row.updated) : row.added === null ? Infinity : row.added * 1000);
    items.push({page:row.page,name:listing.name,game:listing.game,version,build,totals,
      nexus:listing.nexus,updated:listing.updated,at,warning,saved:row.added !== null,
      following:!!row.updated || watched.has(row.page),unread:at > Math.max(row.seen || 0,baseline)});
  }
  return Response.json({items:items.sort((a,b) => b.at-a.at || a.page.localeCompare(b.page))});
}

export async function verifyListing(env, data) {
  const {page, released, version, build, undo} = data;
  if (typeof page !== "string" || !page || page.length > 256) throw new AccountError(400,"Invalid listing.");
  if (undo !== undefined) {
    if (!Number.isSafeInteger(undo)) throw new AccountError(400,"Invalid check.");
    const [,result] = await env.DB.batch([
      env.DB.prepare(`DELETE FROM public_checks WHERE page=? AND checked=? AND EXISTS
        (SELECT 1 FROM maintenance_checks WHERE page=? AND checked=?)`).bind(page,undo,page,undo),
      env.DB.prepare("DELETE FROM maintenance_checks WHERE page=? AND checked=?").bind(page,undo)]);
    if (!result.meta.changes) throw new AccountError(409,"Check changed. Refresh and try again.");
  } else {
    const [registry, history] = await Promise.all([read(env,"project-registry"),read(env,"steam-history")]);
    const listing = Object.hasOwn(registry.pages,page) && registry.pages[page];
    const project = listing && registry.projects[listing.project];
    if (!project || ["retired","deprecated"].includes(project.status)) throw new AccountError(404,"No active listing.");
    const current = context(listing,history[project.steam]);
    if (released !== (listing.updated || "") || version !== current.version || build !== current.build)
      throw new AccountError(409,"Release or Steam build changed. Refresh before verifying.");
    const platform = data.publishPlatform;
    if (platform !== undefined && !["Windows","Linux","Steam Deck","Proton","macOS"].includes(platform))
      throw new AccountError(400,"Invalid platform.");
    const previous = await env.DB.prepare("SELECT checked FROM maintenance_checks WHERE page=?").bind(page).first();
    const checked = Math.max(Math.floor(Date.now()/1000), (previous?.checked || 0)+1);
    const writes = [env.DB.prepare(`INSERT OR REPLACE INTO maintenance_checks
      (page,released,version,build,checked) VALUES(?,?,?,?,?)`).bind(page,released,version,build,checked)];
    if (platform) writes.push(env.DB.prepare(`INSERT OR REPLACE INTO public_checks
      (page,checked,version,platform) VALUES(?,?,?,?)`).bind(page,checked,version,platform));
    await env.DB.batch(writes);
  }
  return Response.json({ok:true});
}

export function report({ projects, pages }, history, now, checks = new Map()) {
  const used = new Map();
  const requires = new Map();
  for (const [key, page] of Object.entries(pages)) {
    requires.set(key, []);
    for (const req of page.requirements || []) {
      if (!req.page || !Object.hasOwn(pages,req.page)) continue;
      if (!used.has(req.page)) used.set(req.page, []);
      used.get(req.page).push(key);
      requires.get(key).push(req.page);
    }
  }
  const related = (edges,key) => dependencyPaths(edges,key).map(path => ({
    page:path.at(-1), name:pages[path.at(-1)].name || path.at(-1),
    via:path.slice(1,-1).map(id => pages[id].name || id)
  }));
  const rows = [];
  for (const [id, project] of Object.entries(projects)) {
    for (const key of project.pages.length ? project.pages : [id]) {
      const page = pages[key];
      const feed = history[project.steam] || {};
      const current = page && context(page,feed);
      const check = checks.get(key);
      const verified = current && check && check.released === (page.updated || "") &&
        check.version === current.version ? check : undefined;
      const baseline = verified?.checked ?? Date.parse(page?.updated) / 1000;
      const age = Number.isFinite(baseline) ? Math.max(0, Math.floor((now - baseline) / day)) : null;
      const after = item => item[0] > baseline && item[0] <= now;
      const posts = (feed.posts || []).filter(after);
      const builds = (feed.builds || []).filter(item => after(item) && String(item[1]) !== verified?.build);
      // A patch can have both a build and a post. Never add these counts together.
      const count = Math.max(posts.length, builds.length);
      const usedBy = related(used,key);
      const changed = related(requires,key).filter(req =>
        Date.parse(pages[req.page]?.updated) / 1000 > baseline);
      const stale = !feed.newsAt || !feed.buildAt || now - Math.min(feed.newsAt, feed.buildAt) > 2 * day;
      const partial = stale || feed.cutoff > baseline || !project.steam || age === null;
      const queue = ["retired", "deprecated"].includes(project.status) ? "Inactive"
        : age >= 90 && count >= 4 ? "Review first"
        : count || changed.length ? "Changed"
        : partial ? "Unknown" : "Quiet";
      const versions = [...new Set((page?.packages || []).map(p => p.version).filter(Boolean))];
      rows.push({
        page: key, project: id, name: page?.name || project.name, game: project.game, kind: project.kind,
        source: page?.nexus ? "Nexus" : "GitHub", status: project.status, engine: project.engine,
        loader: project.loader, steam: project.steam, updated: page?.updated, release: page?.version || versions.join(" / "),
        url: page?.url || "https://github.com/" + project.repository, usedBy,
        impact: new Set(usedBy.map(item => pages[item.page].project || item.page)).size,
        current, verified, queue, age, posts: posts.length, builds: builds.length, latest: posts.slice(0, 5),
        build: builds[0], partial, changed, newsAt: feed.newsAt, buildAt: feed.buildAt,
      });
    }
  }
  return rows;
}

export async function maintenance(env, method) {
  if (method !== "GET") throw new AccountError(405, "Read only.");
  const [registry, history, downloads, feedback, checks] = await Promise.all([
    read(env, "project-registry"), read(env, "steam-history").catch(() => ({})),
    read(env, "download-counts").catch(() => ({})),
    env.DB.prepare(`SELECT c.page,c.version,c.build,c.status,count(*) AS total,max(c.updated) AS updated,
      sum(c.updated >= unixepoch()-604800 AND c.updated > coalesce(m.checked,0)) AS recent
      FROM compatibility c LEFT JOIN maintenance_checks m ON m.page=c.page
        AND m.version=c.version AND m.build=c.build
      GROUP BY c.page,c.version,c.build,c.status`).all(),
    env.DB.prepare("SELECT * FROM maintenance_checks").all(),
  ]);
  if (registry.schemaVersion !== 1) throw new AccountError(502, "Invalid project registry.");
  const rows = report(registry, history, Date.now() / 1000, new Map(checks.results.map(c => [c.page,c])));
  for (const row of rows) {
    const totals = downloads?.[row.page];
    if (!Array.isArray(totals) || !Number.isSafeInteger(totals[0]) || totals[0] < 0) continue;
    row.downloads = totals[0];
    row.approximate = totals[1] === true;
  }
  const byPage = new Map(rows.map(row => [row.page,row]));
  for (const entry of feedback.results) {
    const row = byPage.get(entry.page);
    if (!row) continue;
    const latest = context(registry.pages[row.page], history[row.steam]);
    const current = latest.version === entry.version && latest.build === entry.build;
    (row.feedback ??= []).push({...entry, current});
  }
  return Response.json(rows);
}
