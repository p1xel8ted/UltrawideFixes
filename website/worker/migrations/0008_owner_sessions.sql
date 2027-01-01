-- A dashboard login can outlive its short-lived GitHub credential.
CREATE TABLE owner_sessions (
  digest TEXT PRIMARY KEY,
  account_digest TEXT NOT NULL UNIQUE,
  voter TEXT NOT NULL,
  expires INTEGER NOT NULL
) WITHOUT ROWID;
