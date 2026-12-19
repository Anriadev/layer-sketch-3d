-- Base de datos de la comunidad de Dibujo3D (Cloudflare D1 / SQLite)

CREATE TABLE IF NOT EXISTS users (
  id      TEXT PRIMARY KEY,          -- sha256 del token secreto de la consola
  name    TEXT NOT NULL,
  created INTEGER NOT NULL,
  banned  INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS drawings (
  id      INTEGER PRIMARY KEY AUTOINCREMENT,
  user_id TEXT NOT NULL,
  author  TEXT NOT NULL,
  title   TEXT NOT NULL,
  created INTEGER NOT NULL,
  layers  INTEGER NOT NULL,
  stars   INTEGER NOT NULL DEFAULT 0,
  reports INTEGER NOT NULL DEFAULT 0,
  hidden  INTEGER NOT NULL DEFAULT 0,  -- 1 = oculto (reportes o administrador)
  thumb   BLOB NOT NULL,               -- miniatura 100x60 RGBA, comprimida (zlib)
  data    BLOB NOT NULL,               -- dibujo .d3d completo, comprimido (zlib)
  preview BLOB,                        -- PNG 400x240 para los enlaces compartidos
  challenge TEXT,                      -- clave del reto semanal ("w2919") o NULL
  remix_of INTEGER,                    -- id del dibujo original si es un remix
  remix_author TEXT
);
CREATE INDEX IF NOT EXISTS idx_new  ON drawings(hidden, created DESC);
CREATE INDEX IF NOT EXISTS idx_top  ON drawings(hidden, stars DESC, created DESC);
CREATE INDEX IF NOT EXISTS idx_user ON drawings(user_id, created DESC);
CREATE INDEX IF NOT EXISTS idx_ch   ON drawings(challenge, hidden, stars DESC, created DESC);

CREATE TABLE IF NOT EXISTS stars (
  drawing_id INTEGER NOT NULL,
  user_id    TEXT NOT NULL,
  PRIMARY KEY (drawing_id, user_id)
);

CREATE TABLE IF NOT EXISTS reports (
  drawing_id INTEGER NOT NULL,
  user_id    TEXT NOT NULL,
  created    INTEGER NOT NULL,
  PRIMARY KEY (drawing_id, user_id)
);

-- Bases creadas antes de la v2: aplicar migrations/002.sql
