-- The owner's task list is imported separately, outside the public repository.
CREATE TABLE roadmap (
  id INTEGER PRIMARY KEY,
  section TEXT NOT NULL,
  topic TEXT NOT NULL,
  task TEXT NOT NULL,
  done INTEGER NOT NULL DEFAULT 0 CHECK(done IN (0,1)),
  revision INTEGER NOT NULL DEFAULT 0,
  UNIQUE(section,topic,task)
);
