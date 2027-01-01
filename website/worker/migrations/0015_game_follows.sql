CREATE TABLE game_follows (
  voter TEXT NOT NULL,
  hub TEXT NOT NULL,
  name TEXT NOT NULL,
  added INTEGER NOT NULL,
  PRIMARY KEY (voter, hub)
) WITHOUT ROWID;
