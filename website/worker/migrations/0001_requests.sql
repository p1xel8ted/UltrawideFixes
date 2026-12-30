CREATE TABLE requests (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  name TEXT NOT NULL,
  name_key TEXT NOT NULL,
  store TEXT NOT NULL,
  store_key TEXT NOT NULL,
  resolution TEXT NOT NULL,
  problem TEXT NOT NULL,
  screenshot TEXT,
  created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now')),
  status TEXT NOT NULL DEFAULT 'Pending'
    CHECK (status IN ('Pending', 'Requested', 'Planned', 'In progress', 'Declined', 'Closed')),
  votes INTEGER NOT NULL DEFAULT 0 CHECK (votes >= 0)
);

CREATE UNIQUE INDEX request_name ON requests(name_key) WHERE status <> 'Closed';
CREATE UNIQUE INDEX request_store ON requests(store_key) WHERE status <> 'Closed';
CREATE INDEX public_requests ON requests(votes DESC, id)
  WHERE status NOT IN ('Pending', 'Closed');

CREATE TABLE votes (
  request_id INTEGER NOT NULL REFERENCES requests(id) ON DELETE CASCADE,
  voter TEXT NOT NULL,
  PRIMARY KEY (request_id, voter)
);

-- Keep listing the board proportional to the number of games, even after a merge.
CREATE TRIGGER vote_added AFTER INSERT ON votes BEGIN
  UPDATE requests SET votes = votes + 1 WHERE id = NEW.request_id;
END;
CREATE TRIGGER vote_removed AFTER DELETE ON votes BEGIN
  UPDATE requests SET votes = votes - 1 WHERE id = OLD.request_id;
END;

CREATE TABLE rate_limits (
  hour INTEGER NOT NULL,
  visitor TEXT NOT NULL,
  attempts INTEGER NOT NULL,
  PRIMARY KEY (hour, visitor)
);

CREATE TABLE screenshot_budget (id INTEGER PRIMARY KEY, uploads INTEGER NOT NULL);
CREATE TABLE screenshots (key TEXT PRIMARY KEY, data TEXT NOT NULL);
