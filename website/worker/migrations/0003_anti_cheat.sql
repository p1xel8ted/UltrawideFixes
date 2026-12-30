-- Older requests have no answer. The Worker requires one for new submissions.
ALTER TABLE requests ADD COLUMN anti_cheat TEXT
  CHECK (anti_cheat IN ('Yes', 'Only in multiplayer', 'No', 'Not sure'));
