-- Each source publishes independently. Only complete imports are visible to moderation.
CREATE TABLE library_games (
  source TEXT NOT NULL,
  name TEXT NOT NULL,
  store TEXT NOT NULL,
  store_key TEXT NOT NULL,
  name_key TEXT NOT NULL,
  PRIMARY KEY (source, name, store, store_key)
) WITHOUT ROWID;
CREATE INDEX library_title ON library_games(name_key);
CREATE INDEX library_store ON library_games(store_key) WHERE store_key <> '';

CREATE TABLE library_state (
  source TEXT PRIMARY KEY CHECK (source IN ('steam', 'playnite')),
  synced_at TEXT NOT NULL
);

-- Starting over discards any interrupted upload from the same source.
CREATE TABLE library_parts (
  source TEXT NOT NULL,
  part INTEGER NOT NULL,
  sync_id TEXT NOT NULL,
  total INTEGER NOT NULL,
  games TEXT NOT NULL,
  PRIMARY KEY (source, part)
);
