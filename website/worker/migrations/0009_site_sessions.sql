-- Only identity and a reference to the separately expiring GitHub session.
CREATE TABLE site_sessions (
  digest TEXT PRIMARY KEY,
  account_digest TEXT NOT NULL UNIQUE,
  voter TEXT NOT NULL,
  login TEXT NOT NULL,
  github BLOB NOT NULL,
  github_expires INTEGER NOT NULL,
  refreshing_until INTEGER NOT NULL DEFAULT 0,
  expires INTEGER NOT NULL
) WITHOUT ROWID;
CREATE INDEX site_session_expiry ON site_sessions(expires);
