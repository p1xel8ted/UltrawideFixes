-- The session token is hashed. The short-lived GitHub token is encrypted by the Worker.
CREATE TABLE account_sessions (
  digest TEXT PRIMARY KEY,
  voter TEXT NOT NULL,
  login TEXT NOT NULL,
  github BLOB NOT NULL,
  expires INTEGER NOT NULL
) WITHOUT ROWID;
CREATE INDEX session_expiry ON account_sessions(expires);

CREATE TABLE account_saves (
  voter TEXT NOT NULL,
  page TEXT NOT NULL,
  PRIMARY KEY (voter, page)
) WITHOUT ROWID;

CREATE TABLE account_follows (
  voter TEXT NOT NULL,
  page TEXT NOT NULL,
  updated TEXT NOT NULL,
  PRIMARY KEY (voter, page)
) WITHOUT ROWID;

-- A vote alone cannot establish who submitted a request. Guest submissions stay unassigned.
ALTER TABLE requests ADD COLUMN owner TEXT;
CREATE INDEX account_requests ON requests(owner) WHERE owner IS NOT NULL;
CREATE INDEX account_votes ON votes(voter, request_id);
