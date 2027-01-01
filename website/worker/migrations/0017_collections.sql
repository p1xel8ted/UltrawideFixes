CREATE TABLE collections (
  id TEXT PRIMARY KEY,
  author TEXT NOT NULL,
  draft TEXT NOT NULL,
  state TEXT NOT NULL CHECK(state IN ('draft','submitted','changes','rejected','published','unpublished')),
  feedback TEXT NOT NULL DEFAULT '',
  revision INTEGER NOT NULL DEFAULT 1,
  live TEXT,
  featured INTEGER NOT NULL DEFAULT 0,
  published INTEGER,
  modified INTEGER NOT NULL
);
CREATE INDEX collections_author ON collections(author);
CREATE TABLE collection_members (
  collection TEXT NOT NULL REFERENCES collections(id) ON DELETE CASCADE,
  voter TEXT NOT NULL,
  followed INTEGER,
  liked INTEGER NOT NULL DEFAULT 0,
  PRIMARY KEY(collection,voter)
) WITHOUT ROWID;
CREATE INDEX collection_followers ON collection_members(voter,followed);
