CREATE TABLE reactions (
  page TEXT NOT NULL,
  reaction TEXT NOT NULL CHECK (reaction IN ('+1', 'heart', 'hooray', 'rocket')),
  voter TEXT NOT NULL,
  PRIMARY KEY (page, reaction, voter)
) WITHOUT ROWID;

-- Read at most four totals per game, even on a heavily visited page.
CREATE TABLE reaction_counts (
  page TEXT NOT NULL,
  reaction TEXT NOT NULL,
  total INTEGER NOT NULL CHECK (total >= 0),
  PRIMARY KEY (page, reaction)
) WITHOUT ROWID;

CREATE TRIGGER reaction_added AFTER INSERT ON reactions BEGIN
  INSERT INTO reaction_counts (page, reaction, total) VALUES (NEW.page, NEW.reaction, 1)
    ON CONFLICT (page, reaction) DO UPDATE SET total = total + 1;
END;
CREATE TRIGGER reaction_removed AFTER DELETE ON reactions BEGIN
  UPDATE reaction_counts SET total = total - 1 WHERE page = OLD.page AND reaction = OLD.reaction;
END;
