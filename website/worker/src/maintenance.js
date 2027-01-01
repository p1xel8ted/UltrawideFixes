import { AccountError } from "./account.js";

const day = 86400;

async function read(env, name) {
  const url = new URL("/UltrawideFixes/" + name + ".json", env.SITE_ORIGIN);
  const response = await fetch(url, { redirect: "manual", signal: AbortSignal.timeout(10000) });
  if (!response.ok) throw new AccountError(502, "Could not load " + name + ".");
  return response.json();
}

export function report({ projects, pages }, history, now) {
  const used = new Map();
  for (const [key, page] of Object.entries(pages)) {
    for (const req of page.requirements || []) {
      if (!req.page) continue;
      if (!used.has(req.page)) used.set(req.page, []);
      used.get(req.page).push({ name: page.name, page: key });
    }
  }
  const rows = [];
  for (const [id, project] of Object.entries(projects)) {
    for (const key of project.pages.length ? project.pages : [id]) {
      const page = pages[key];
      const feed = history[project.steam] || {};
      const baseline = Date.parse(page?.updated) / 1000;
      const age = Number.isFinite(baseline) ? Math.max(0, Math.floor((now - baseline) / day)) : null;
      const after = item => item[0] > baseline && item[0] <= now;
      const posts = (feed.posts || []).filter(after);
      const builds = (feed.builds || []).filter(after);
      // A patch can have both a build and a post. Never add these counts together.
      const count = Math.max(posts.length, builds.length);
      const changed = (page?.requirements || []).filter(req => req.page &&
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
        url: page?.url || "https://github.com/" + project.repository, usedBy: used.get(key) || [],
        queue, age, posts: posts.length, builds: builds.length, latest: posts.slice(0, 5),
        build: builds[0], partial, changed, newsAt: feed.newsAt, buildAt: feed.buildAt,
      });
    }
  }
  return rows;
}

export async function maintenance(env, method) {
  if (method !== "GET") throw new AccountError(405, "Read only.");
  const [registry, history] = await Promise.all([
    read(env, "project-registry"), read(env, "steam-history").catch(() => ({})),
  ]);
  if (registry.schemaVersion !== 1) throw new AccountError(502, "Invalid project registry.");
  return Response.json(report(registry, history, Date.now() / 1000));
}
