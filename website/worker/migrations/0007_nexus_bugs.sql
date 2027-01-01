CREATE TABLE nexus_bugs (
  id INTEGER PRIMARY KEY CHECK (id = 1),
  checked INTEGER NOT NULL,
  counts TEXT NOT NULL
);
