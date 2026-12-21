-- sql demo
CREATE TABLE users (id INTEGER PRIMARY KEY, name VARCHAR(64) NOT NULL);
SELECT id, name FROM users WHERE id > 10 ORDER BY name LIMIT 5;
UPDATE users SET name = 'x' WHERE id = 1;
INSERT INTO users (id, name) VALUES (2, 'bob');
