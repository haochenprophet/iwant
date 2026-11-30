CREATE TABLE t (id int, name text, score int);
INSERT INTO t VALUES (1, 'a', 10), (2, 'b', 20), (3, 'c', 30);
SELECT id, name FROM t WHERE score >= 20 ORDER BY score DESC;
