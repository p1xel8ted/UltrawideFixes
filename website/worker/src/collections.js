import { AccountError, hash } from "./account.js";
import { catalog } from "./maintenance.js";

function fail(code = 400, text = "Invalid collection.") {
  throw new AccountError(code,text);
}
function field(text, max, required = false) {
  if (typeof text !== "string" || text.length > max || (required && !text.trim())) fail();
  return text.trim();
}

// Validate the full dependency chain on submission, approval and subsequent reads.
function inspect(registry, item, snapshot = false) {
  const seen = new Set(), versions = {}, issues = [];
  function visit(key) {
    if (seen.has(key)) return;
    seen.add(key);
    const page = registry.pages[key];
    const project = page && registry.projects[page.project];
    if (!page?.listed || project?.status !== "listed" || project.kind !== "mod") {
      issues.push(key);
      return;
    }
    versions[key] = page.version || "";
    if (item.versions && item.versions[key] !== versions[key]) issues.push(key);
    for (const req of page.requirements || []) if (req.page) visit(req.page);
  }
  item.pages.forEach(visit);
  if (snapshot) {
    if (issues.length) fail(409,"One or more mods or dependencies are no longer available.");
    item.versions = versions;
    item.game = registry.pages[item.pages[0]].game;
  } else {
    for (const key of Object.keys(item.versions || {})) if (!seen.has(key)) issues.push(key);
  }
  return issues;
}

function reviewRow(row,registry) {
  const {id,state,revision,feedback,featured,modified} = row;
  const draft = JSON.parse(row.draft), live = JSON.parse(row.live);
  return {id,state,revision,feedback,featured,modified,draft,live,
    issues:inspect(registry,draft),liveIssues:live ? inspect(registry,live) : []};
}

export async function collectionList(env,session,owner = false) {
  const db = env.DB;
  // Only the immutable approved snapshot can be included in the public query.
  const {results} = owner ? {results:[]} : await db.prepare(`SELECT c.id,c.live,c.featured,c.published,
      (SELECT count(*) FROM collection_members WHERE collection=c.id AND liked=1) likes,
      m.liked,m.followed FROM collections c LEFT JOIN collection_members m
      ON m.collection=c.id AND m.voter=? WHERE c.live IS NOT NULL
      ORDER BY c.featured DESC,c.published DESC`).bind(session?.voter || "").all();
  const privateRows = owner ? await db.prepare("SELECT * FROM collections WHERE state='submitted' OR live IS NOT NULL ORDER BY state='submitted' DESC, modified DESC").all()
    : session ? await db.prepare(`SELECT c.*,s.collection IS NOT NULL shared FROM collections c
        LEFT JOIN collection_shares s ON s.collection=c.id WHERE author=? ORDER BY modified DESC`).bind(session.voter).all() : {results:[]};
  if (!results.length && !privateRows.results.length) return Response.json({published:[],mine:[]});
  const {registry} = await catalog(env);
  const published = results.map(({live,id,featured,published,likes,liked,followed}) => {
    const item = JSON.parse(live);
    return {...item,id,featured,published,likes,liked:!!liked,following:!!followed,issues:inspect(registry,item)};
  });
  const mine = privateRows.results.map(row => {
    if (owner && row.state !== "submitted") row.draft = row.live;
    const result = reviewRow(row,registry);
    if (!owner) result.shared = !!row.shared;
    if (owner) {
      result.names = {};
      for (const key of Object.keys(result.draft.versions)) {
        result.names[key] = registry.pages[key]?.name || key;
      }
    }
    return result;
  });
  return Response.json({published,mine});
}

async function checked(statement) {
  if (!(await statement.run()).meta.changes) fail(409,"Collection changed. Refresh and try again.");
}

export async function sharedCollection(env,{token}) {
  if (typeof token !== "string" || !/^[a-f0-9]{64}$/.test(token)) fail();
  const row = await env.DB.prepare("SELECT snapshot FROM collection_shares WHERE digest=?").bind(await hash(token)).first();
  if (!row) fail(404,"Collection unavailable.");
  const item = JSON.parse(row.snapshot);
  return Response.json({...item,issues:inspect((await catalog(env)).registry,item)});
}

export async function changeCollection(env, session, data) {
  const {action,id,revision,active} = data;
  const db = env.DB, now = Date.now();
  if (id !== undefined && (typeof id !== "string" || !/^[a-f0-9-]{36}$/.test(id))) fail();
  if (action === "share" || action === "revoke") {
    if (!id || !Number.isSafeInteger(revision)) fail();
    if (action === "revoke") {
      await checked(db.prepare(`DELETE FROM collection_shares WHERE collection=? AND collection IN
        (SELECT id FROM collections WHERE author=? AND revision=?)`).bind(id,session.voter,revision));
      return Response.json({ok:true});
    }
    // Only a digest is retained. Replacing a snapshot invalidates the old URL.
    const token = Array.from(crypto.getRandomValues(new Uint8Array(32)),b=>b.toString(16).padStart(2,"0")).join("");
    await checked(db.prepare(`INSERT OR REPLACE INTO collection_shares(collection,digest,snapshot)
      SELECT id,?,draft FROM collections WHERE id=? AND author=? AND revision=?`)
      .bind(await hash(token),id,session.voter,revision));
    return Response.json({token});
  }
  if (["like","follow"].includes(action)) {
    if (!id || typeof active !== "boolean") fail();
    const column = action === "like" ? "liked" : "followed";
    const value = action === "like" ? Number(active) : active ? now : null;
    await checked(db.prepare(`INSERT INTO collection_members(collection,voter,${column})
      SELECT id,?,? FROM collections WHERE id=? AND live IS NOT NULL
      ON CONFLICT(collection,voter) DO UPDATE SET ${column}=excluded.${column}`).bind(session.voter,value,id));
    return Response.json({ok:true});
  }
  if (!["save","submit"].includes(action)) fail();
  const submit = action === "submit";
  const pages = data.pages;
  if (!Array.isArray(pages) || pages.length < (submit ? 2 : 1) || pages.length > 24 ||
      new Set(pages).size !== pages.length || pages.some(p=>typeof p !== "string" || !/^mod:[a-z0-9_-]+\/[0-9]+$/.test(p)) ||
      new Set(pages.map(p=>p.split("/")[0])).size !== 1) fail();
  const item = {title:field(data.title,80,true),description:field(data.description,800,submit),
    configuration:field(data.configuration,1500),pages,login:session.login};
  inspect((await catalog(env)).registry,item,true);
  const state = submit ? "submitted" : "draft", key = id || crypto.randomUUID();
  if (!id) {
    const result = await db.prepare(`INSERT INTO collections(id,author,draft,state,modified)
      SELECT ?,?,?,?,? WHERE (SELECT count(*) FROM collections WHERE author=?)<50`)
      .bind(key,session.voter,JSON.stringify(item),state,now,session.voter).run();
    if (!result.meta.changes) fail(409,"Collection limit reached.");
  } else {
    if (!Number.isSafeInteger(revision)) fail();
    await checked(db.prepare(`UPDATE collections SET draft=?,state=?,feedback='',modified=?,revision=revision+1
      WHERE id=? AND author=? AND revision=?`).bind(JSON.stringify(item),state,now,id,session.voter,revision));
  }
  return Response.json({id:key});
}

export async function reviewCollection(env, data) {
  const {action,id,revision} = data;
  if (typeof id !== "string" || !Number.isSafeInteger(revision)) fail();
  const db = env.DB, now = Date.now();
  const row = await db.prepare("SELECT * FROM collections WHERE id=? AND revision=?").bind(id,revision).first();
  if (!row) fail(409,"Collection changed. Refresh and try again.");
  let {state,live,featured,published,feedback} = row;
  if (["approve","changes","reject"].includes(action) && state === "submitted") {
    feedback = field(data.feedback || "",600,action === "changes");
    if (action === "approve") {
      const item = JSON.parse(row.draft);
      inspect((await catalog(env)).registry,item,true);
      live = JSON.stringify(item);
      published = now;
      state = "published";
    } else state = action === "changes" ? "changes" : "rejected";
  } else if (live && action === "feature") {
    featured = Number(!featured);
  } else if (live && action === "unpublish") {
    live = published = null;
    featured = 0;
    if (state === "published") state = "unpublished";
    feedback = field(data.feedback || "",600);
  } else fail();
  await checked(db.prepare(`UPDATE collections SET state=?,live=?,featured=?,published=?,feedback=?,modified=?,revision=revision+1
    WHERE id=? AND revision=?`).bind(state,live,featured,published,feedback,now,id,revision));
  return Response.json({ok:true});
}
