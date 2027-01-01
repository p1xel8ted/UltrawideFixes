CREATE TABLE library_views (
  voter TEXT NOT NULL,
  section TEXT NOT NULL,
  settings TEXT NOT NULL,
  PRIMARY KEY(voter,section)
) WITHOUT ROWID;
CREATE TABLE recent_projects (
  voter TEXT NOT NULL,
  page TEXT NOT NULL,
  viewed INTEGER NOT NULL,
  PRIMARY KEY(voter,page)
) WITHOUT ROWID;
CREATE TABLE fix_selections (
  voter TEXT NOT NULL,
  page TEXT NOT NULL,
  selected TEXT NOT NULL,
  PRIMARY KEY(voter,page)
) WITHOUT ROWID;
CREATE TABLE saved_collections (
  voter TEXT NOT NULL,
  ref TEXT NOT NULL,
  PRIMARY KEY(voter,ref)
) WITHOUT ROWID;
CREATE TABLE collection_shares (
  collection TEXT PRIMARY KEY REFERENCES collections(id) ON DELETE CASCADE,
  digest TEXT UNIQUE NOT NULL,
  snapshot TEXT NOT NULL
);
