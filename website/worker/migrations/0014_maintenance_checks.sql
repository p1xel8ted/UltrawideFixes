CREATE TABLE maintenance_checks (
  page TEXT PRIMARY KEY,
  released TEXT NOT NULL,
  version TEXT NOT NULL,
  build TEXT NOT NULL,
  checked INTEGER NOT NULL
);
