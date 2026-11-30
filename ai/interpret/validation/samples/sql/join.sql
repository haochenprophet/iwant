CREATE TABLE users (id int, name text);
CREATE TABLE orders (id int, user_id int, amount int);
INSERT INTO users VALUES (1, 'a'), (2, 'b');
INSERT INTO orders VALUES (10, 1, 30);
SELECT u.name, o.amount FROM users u LEFT JOIN orders o ON u.id = o.user_id ORDER BY u.name;
SELECT name FROM users;
