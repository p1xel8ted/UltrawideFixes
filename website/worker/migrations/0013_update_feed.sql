ALTER TABLE account_saves ADD COLUMN added INTEGER NOT NULL DEFAULT 0;
UPDATE account_saves SET added = unixepoch();

CREATE TABLE feed_reads (
  voter TEXT NOT NULL,
  page TEXT NOT NULL,
  seen INTEGER NOT NULL,
  PRIMARY KEY (voter, page)
) WITHOUT ROWID;
