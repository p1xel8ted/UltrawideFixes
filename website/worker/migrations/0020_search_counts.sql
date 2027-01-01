CREATE TABLE search_counts (
  day INTEGER NOT NULL,
  language TEXT NOT NULL,
  searches INTEGER NOT NULL,
  empty INTEGER NOT NULL,
  PRIMARY KEY(day, language)
) WITHOUT ROWID;
