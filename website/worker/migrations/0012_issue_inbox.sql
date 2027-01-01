CREATE TABLE issue_inbox (
  id INTEGER PRIMARY KEY CHECK (id = 1),
  checked INTEGER NOT NULL,
  items TEXT NOT NULL
);
CREATE TABLE issue_reviews (
  item TEXT PRIMARY KEY,
  revision TEXT NOT NULL
) WITHOUT ROWID;
