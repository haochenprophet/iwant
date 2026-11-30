-- code_v3_tree_query.sql
-- read-only query templates for the P71 code tree tables (P84): `code_tree_node` + `tree_stats`.
-- Prerequisite: doc/code-database/code_v3_code_tree.sql has created the table/view (P71);
-- rows are maintained by ai/code-package/tools/tree_import.py from `code tree <src> <kdb> <json>`.
-- `code_tree_node` columns: file,node_index,parent_index,kind,name,type,path,line,col,depth;
-- `path` is built by Ccode_tree::path_of() as "Module <name>/Class <name>/..." (levels joined by `/`).
-- This file intentionally contains ONLY comments and SELECT statements: no CREATE/INSERT/UPDATE,
-- so it is safe to run against the `code` database (it never changes data).
-- Usage:
--   mysql -uroot -p code < doc/code-database/code_v3_tree_query.sql
--   (or copy one template and replace the sample literals with real filter values)
-- Static gate: ai/code-package/tools/tree_query_sql_check.py (expects 5 SELECT templates).

-- [1] by kind: node count per kind over all imported files.
-- Add `WHERE kind='Function'` (before GROUP BY) to filter a single kind instead.
SELECT `kind`, COUNT(*) AS `nodes`, COUNT(DISTINCT `file`) AS `files`, MAX(`depth`) AS `max_depth`
FROM `code_tree_node`
GROUP BY `kind`
ORDER BY `nodes` DESC, `kind`;

-- [2] by name: substring match on `name`; use `name`='add' for an exact match.
SELECT `file`, `node_index`, `kind`, `name`, `type`, `path`, `line`, `col`
FROM `code_tree_node`
WHERE `name` LIKE '%add%'
ORDER BY `file`, `node_index`
LIMIT 100;

-- [3] by path: subtree prefix match, e.g. everything below the Demo class.
-- `path` is the node path (not a file-system path); `/` separates levels.
SELECT `file`, `node_index`, `kind`, `name`, `path`, `depth`, `line`
FROM `code_tree_node`
WHERE `path` LIKE 'Module module/Class Demo%'
ORDER BY `file`, `node_index`;

-- [4] per-file statistics: the P71 `tree_stats` view (one row per imported `file`).
SELECT `file`, `nodes`, `classes`, `functions`, `variables`, `parameters`
FROM `tree_stats`
ORDER BY `nodes` DESC, `file`
LIMIT 50;

-- [5] top-N by nesting depth: deepest functions/constructors/destructors.
-- Raise/lower LIMIT n to scan more/fewer rows; drop the WHERE to rank all kinds by depth.
SELECT `file`, `kind`, `name`, `type`, `path`, `line`, `depth`
FROM `code_tree_node`
WHERE `kind` IN ('Function','Constructor','Destructor')
ORDER BY `depth` DESC, `file`, `node_index`
LIMIT 20;
