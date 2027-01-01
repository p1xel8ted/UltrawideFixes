CREATE TABLE compatibility (
  page TEXT NOT NULL,
  version TEXT NOT NULL,
  build TEXT NOT NULL,
  voter TEXT NOT NULL,
  status TEXT NOT NULL CHECK(status IN ('working','partial','broken')),
  note TEXT NOT NULL CHECK(length(note) <= 500),
  updated INTEGER NOT NULL,
  PRIMARY KEY(page, version, build, voter)
) WITHOUT ROWID;
