CREATE TABLE info(  key1 TEXT,  value1 TEXT,  key2 TEXT,  value2 TEXT,  key3 TEXT,  value3 TEXT,  key4 TEXT,  value4 TEXT);
CREATE TABLE IF NOT EXISTS "files"(
  [path] TEXT, 
  [downloaded] NUM);
CREATE TABLE IF NOT EXISTS "queue"(command TEXT, table_name TEXT, row_key TEXT, row_subkey TEXT, column TEXT, value TEXT, state NUM);
CREATE TABLE files1(kind TEXT, path TEXT, downloaded TEXT);
CREATE TABLE IF NOT EXISTS "presets"(hash TEXT, name TEXT, author TEXT, liked TEXT, version NUM, custom TEXT);
CREATE TABLE IF NOT EXISTS "pack_positions"(preset TEXT, pack TEXT, position INT);
CREATE TABLE IF NOT EXISTS "packs"(name TEXT, teaser TEXT, image_hash TEXT);
