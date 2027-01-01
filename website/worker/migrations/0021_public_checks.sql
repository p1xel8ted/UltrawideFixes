CREATE TABLE public_checks (
  page TEXT NOT NULL,
  checked INTEGER NOT NULL,
  version TEXT NOT NULL,
  platform TEXT NOT NULL,
  PRIMARY KEY(page,checked)
) WITHOUT ROWID;
