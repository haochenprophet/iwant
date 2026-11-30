CREATE TABLE t (id int, v int);
INSERT INTO t VALUES (1, 10), (2, 20), (3, 30);
UPDATE t SET v = v + 1 WHERE id >= 2;
SELECT id, v FROM t ORDER BY id;
DELETE FROM t WHERE id = 1;
SELECT id, v FROM t ORDER BY id;
