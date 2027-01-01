import {AccountError,hash,validPage} from "./account.js";

function invalid() {
  throw new AccountError(400,"Invalid library update.");
}

export async function libraryData(db,voter) {
  // Mod reactions use a different account key for each page. Reuse those
  // selections without changing how public totals or guest reactions work.
  const [recent,fixes,mods,collections,likes] = await db.batch([
    db.prepare("SELECT page,viewed FROM recent_projects WHERE voter=? ORDER BY viewed DESC").bind(voter),
    db.prepare("SELECT page,selected FROM fix_selections WHERE voter=?").bind(voter),
    db.prepare("SELECT DISTINCT page FROM reaction_counts WHERE page LIKE 'mod:%' AND total>0"),
    db.prepare("SELECT ref FROM saved_collections WHERE voter=?").bind(voter),
    db.prepare("SELECT collection FROM collection_members WHERE voter=? AND liked=1").bind(voter)
  ]);
  const keys = await Promise.all(mods.results.map(async ({page}) =>
    [page,await hash(page+"/account/"+voter)]));
  const selections = await db.prepare(`SELECT r.page,r.reaction FROM json_each(?) k JOIN reactions r
    ON r.page=json_extract(k.value,'$[0]') AND r.voter=json_extract(k.value,'$[1]')`).bind(JSON.stringify(keys)).all();
  const reactions = Object.fromEntries(fixes.results.map(row=>[row.page,JSON.parse(row.selected)]));
  for (const {page,reaction} of selections.results) (reactions[page] ||= []).push(reaction);
  return Response.json({recent:recent.results,reactions,collections:collections.results.map(r=>r.ref),
    likes:likes.results.map(row=>row.collection)});
}

export async function changeLibrary(env,voter,data,checkPage) {
  const db = env.DB;
  switch (data.action) {
    case "view": {
      const {section,query,sort,layout,game} = data;
      if (!["all","saved","requests","mods","savedMods","library"].includes(section) ||
          !["popular","newest","name","downloads","updated","endorsements","recent","reactions"].includes(sort) ||
          !["list","grid"].includes(layout) || typeof query!=="string" || query.length>180 ||
          typeof game!=="string" || !/^[a-z0-9_-]{0,80}$/.test(game)) invalid();
      await db.prepare("INSERT OR REPLACE INTO library_views(voter,section,settings) VALUES(?,?,?)")
        .bind(voter,section,JSON.stringify({query,sort,layout,game})).run();
      break;
    }
    case "recent": {
      if (!validPage(data.page)) invalid();
      await checkPage(env,data.page);
      await db.batch([
        db.prepare("INSERT OR REPLACE INTO recent_projects VALUES(?,?,?)").bind(voter,data.page,Date.now()),
        db.prepare(`DELETE FROM recent_projects WHERE voter=?1 AND page NOT IN
          (SELECT page FROM recent_projects WHERE voter=?1 ORDER BY viewed DESC LIMIT 30)`).bind(voter)
      ]);
      break;
    }
    case "clear":
      await db.prepare("DELETE FROM recent_projects WHERE voter=?").bind(voter).run();
      break;
    case "import": {
      const pages = data.pages;
      if (!Array.isArray(pages) || pages.length>500 || !pages.every(validPage)) invalid();
      for (const page of new Set(pages)) await checkPage(env,page);
      await db.prepare(`INSERT OR IGNORE INTO account_saves(voter,page,added)
        SELECT ?,value,unixepoch() FROM json_each(?)`).bind(voter,JSON.stringify(pages)).run();
      break;
    }
    case "collection": {
      const {ref,active} = data;
      if (typeof ref!=="string" || !/^(starter:[a-z0-9_-]{1,80}|community:[a-f0-9-]{36})$/.test(ref) ||
          typeof active!=="boolean") invalid();
      if (active && ref.startsWith("community:") &&
          !await db.prepare("SELECT 1 FROM collections WHERE id=? AND live IS NOT NULL").bind(ref.slice(10)).first()) invalid();
      if (active) {
        const result = await db.prepare(`INSERT OR REPLACE INTO saved_collections
          SELECT ?1,?2 WHERE (SELECT count(*) FROM saved_collections WHERE voter=?1)<500
          OR EXISTS (SELECT 1 FROM saved_collections WHERE voter=?1 AND ref=?2)`).bind(voter,ref).run();
        if (!result.meta.changes) throw new AccountError(409,"Collection limit reached.");
      }
      else await db.prepare("DELETE FROM saved_collections WHERE voter=? AND ref=?").bind(voter,ref).run();
      break;
    }
    default: invalid();
  }
  return Response.json({ok:true});
}
