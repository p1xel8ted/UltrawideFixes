// Title matches are hints only. A store-specific ID is required for an exact match.
function titleKey(name) {
  return name.replace(/[™℠®©]/gu, "").normalize("NFKD").toLowerCase().replace(/[^\p{L}\p{N}]/gu, "");
}

function validText(value, limit) {
  return typeof value === "string" && value.length <= limit && value.trim() && !/\p{Cc}/u.test(value);
}

export function libraryPart(headers, { games }) {
  let id = headers.get("X-Library-Sync");
  let part = headers.get("X-Library-Part");
  let total = headers.get("X-Library-Parts");
  if (id === null && part === null && total === null) {
    id = crypto.randomUUID();
    part = total = "1";
  }
  if (!/^[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}$/i.test(id) ||
      !/^[1-9]\d?$/.test(part) || !/^[1-9]\d?$/.test(total) || Number(part) > Number(total) || Number(total) > 40 ||
      !Array.isArray(games) || !games.length || games.length > 500) return null;

  const entries = [];
  for (const game of games) {
    if (!validText(game?.name, 300) || !validText(game.store, 64)) return null;
    const name = game.name.trim();
    const store = game.store.trim();
    if (store.toLowerCase() === "steam" || game.appId !== undefined) return null;
    entries.push([name, store, "", titleKey(name)]);
  }
  return { id, part: Number(part), total: Number(total), entries };
}

// Append these statements to the final upload batch. One D1 transaction publishes
// the snapshot, writing only changed titles and leaving the other source intact.
function publish(db, source, id, total) {
  const query = sql => db.prepare(sql).bind(source, id, total);
  const complete = `EXISTS (SELECT 1 FROM library_parts
    WHERE source = ?1 AND sync_id = ?2 AND total = ?3 AND part = total)`;
  const incoming = "FROM library_parts p, json_each(p.games) g WHERE p.source = ?1";
  return [
    query(`DELETE FROM library_games WHERE source = ?1 AND ${complete} AND (name, store, store_key) IN (
      SELECT name, store, store_key FROM library_games WHERE source = ?1 EXCEPT
      SELECT g.value ->> 0, g.value ->> 1, g.value ->> 2 ${incoming})`),
    query(`INSERT OR IGNORE INTO library_games (source, name, store, store_key, name_key)
      SELECT ?1, g.value ->> 0, g.value ->> 1, g.value ->> 2, g.value ->> 3 ${incoming} AND ${complete}`),
    query(`INSERT OR REPLACE INTO library_state (source, synced_at)
      SELECT ?1, strftime('%Y-%m-%dT%H:%M:%fZ', 'now') WHERE ${complete}`),
    query(`DELETE FROM library_parts WHERE source = ?1 AND ${complete}`),
  ];
}

export async function saveLibraryPart(db, { id, part, total, entries }) {
  const statements = [];
  if (part === 1) statements.push(db.prepare("DELETE FROM library_parts WHERE source = 'playnite'"));
  // Accept the next sequential part only, even when two uploads race.
  statements.push(db.prepare(`INSERT INTO library_parts (source, sync_id, part, total, games)
    SELECT 'playnite', ?1, ?2, ?3, ?4 WHERE ?2 = 1 OR (
      SELECT sync_id = ?1 AND part = ?2 - 1 AND total = ?3 FROM library_parts
      WHERE source = 'playnite' ORDER BY part DESC LIMIT 1
    ) RETURNING part`).bind(id, part, total, JSON.stringify(entries)));

  if (part === total) statements.push(...publish(db, "playnite", id, total));
  const results = await db.batch(statements);
  return results[part === 1 ? 1 : 0].results.length > 0;
}

export function steamConfig(env) {
  try {
    const { key, steamId } = JSON.parse(env.STEAM_LIBRARY);
    if (typeof key === "string" && /^[0-9a-f]{32}$/i.test(key) &&
        typeof steamId === "string" && /^\d{17}$/.test(steamId)) return { key, steamId };
  } catch {
    // Never echo the secret or a JSON parser error.
  }
  return null;
}

export async function syncSteam(db, { key, steamId }) {
  try {
    const url = new URL("https://api.steampowered.com/IPlayerService/GetOwnedGames/v1/");
    url.search = new URLSearchParams({
      steamid: steamId, include_appinfo: "1", include_played_free_games: "0", format: "json",
    });
    const result = await fetch(url, {
      headers: { "x-webapi-key": key }, redirect: "manual", signal: AbortSignal.timeout(15_000),
    });
    if (result.status !== 200 || Number(result.headers.get("Content-Length")) > 12_582_912) return 0;
    const { response } = await result.json();
    const games = response?.games;
    if (!Array.isArray(games) || !games.length || games.length > 20_000 || games.length !== response.game_count) return 0;

    const seen = new Set();
    const id = crypto.randomUUID();
    const total = Math.ceil(games.length / 500);
    const statements = [];
    for (let part = 1; part <= total; part++) {
      const entries = [];
      for (const { name, appid } of games.slice((part - 1) * 500, part * 500)) {
        if (!validText(name, 300) || !Number.isInteger(appid) || appid < 1 || appid > 0xffffffff || seen.has(appid)) return 0;
        seen.add(appid);
        entries.push([name.trim(), "Steam", "steam:" + appid, titleKey(name)]);
      }
      statements.push(db.prepare(`INSERT INTO library_parts (source, sync_id, part, total, games)
        VALUES ('steam', ?, ?, ?, ?)`).bind(id, part, total, JSON.stringify(entries)));
    }
    await db.batch([...statements, ...publish(db, "steam", id, total)]);
    return games.length;
  } catch {
    // Upstream failures and parse errors can contain account or library data.
    return 0;
  }
}

const syncTime = `SELECT max(synced_at) AS syncedAt,
  max(CASE WHEN source = 'steam' THEN synced_at END) AS steamSyncedAt,
  max(CASE WHEN source = 'playnite' THEN synced_at END) AS playniteSyncedAt FROM library_state`;

export async function readLibrary(db) {
  const [state, games] = await db.batch([
    db.prepare(syncTime),
    db.prepare("SELECT DISTINCT name, store FROM library_games ORDER BY name COLLATE NOCASE, store COLLATE NOCASE"),
  ]);
  return { ...state.results[0], games: games.results };
}

export async function lookupOwnership(db, requests) {
  if (!requests.length) return [];
  try {
    const keys = requests.map(row => [row.store_key, titleKey(row.name)]);
    // Both lookups use indexes, with one round trip for the entire moderation queue.
    const [state, matches] = await db.batch([
      db.prepare(syncTime),
      db.prepare(`SELECT r.key AS idx, g.store, 1 AS exact
        FROM json_each(?1) r JOIN library_games g ON g.store_key = r.value ->> 0 AND g.store_key <> ''
        UNION ALL
        SELECT r.key AS idx, g.store, 0 AS exact
        FROM json_each(?1) r JOIN library_games g ON g.name_key = r.value ->> 1 AND g.name_key <> ''
        ORDER BY exact DESC, store`).bind(JSON.stringify(keys)),
    ]);
    const { steamSyncedAt, playniteSyncedAt } = state.results[0];
    const oldest = [steamSyncedAt, playniteSyncedAt].filter(Boolean).sort()[0] ?? null;
    const results = requests.map(() => ({ status: oldest ? "missing" : "unavailable", stores: [], syncedAt: oldest }));
    for (const { idx, store, exact } of matches.results) {
      const item = results[idx];
      if (!exact && item.status === "exact") continue;
      item.status = exact ? "exact" : "possible";
      const syncedAt = store === "Steam" ? steamSyncedAt : playniteSyncedAt;
      if (!item.stores.length || syncedAt < item.syncedAt) item.syncedAt = syncedAt;
      if (!item.stores.includes(store)) item.stores.push(store);
    }
    return results;
  } catch {
    // Keep moderation available even when the library cannot be read.
    console.warn("Game library lookup unavailable.");
    return requests.map(() => ({ status: "unavailable", stores: [], syncedAt: null }));
  }
}
