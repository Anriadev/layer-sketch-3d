ALTER TABLE drawings ADD COLUMN challenge TEXT;
ALTER TABLE drawings ADD COLUMN remix_of INTEGER;
ALTER TABLE drawings ADD COLUMN remix_author TEXT;
ALTER TABLE drawings ADD COLUMN preview BLOB;
CREATE INDEX IF NOT EXISTS idx_ch ON drawings(challenge, hidden, stars DESC, created DESC);
