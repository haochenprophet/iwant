-- code_v3_help_text.sql
-- data-driven CLI help text for the code package (P74): one row per help topic.
-- The same 11 rows are mirrored in ai/code-package/validation/knowledge/help_text.kdb;
-- ai/code-package/tools/help_text_check.py keeps the two files in sync.
-- mysql -uroot -p code < doc/code-database/code_v3_help_text.sql

CREATE TABLE IF NOT EXISTS `help_text` (
  `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `topic` VARCHAR(32) NOT NULL,
  `command` VARCHAR(64) NOT NULL DEFAULT '',
  `body` VARCHAR(1024) NOT NULL DEFAULT '',
  `priority` INT NOT NULL DEFAULT 100,
  `enabled` TINYINT NOT NULL DEFAULT 1,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uk_help_text_topic` (`topic`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- `command` is the CLI command served by the row; '' means the global help topic.
-- Priorities are spaced by 10 so new topics can be inserted without renumbering.
INSERT INTO `help_text` (`topic`,`command`,`body`,`priority`,`enabled`) VALUES
  ('general','','Usage:code_cli.exe <command> [args]; help | help <topic>; -h/--help accepted',10,1),
  ('tree','tree','tree <source_file> <knowledge.kdb> [language] [json_out]; data-driven help',20,1),
  ('tree_find','tree_find','tree_find <source> <kdb> <kind> [name]; exact then contains',21,1),
  ('opt','opt','opt <source> <kdb> [target] [out]; rule pipeline',30,1),
  ('scan','scan','scan <dir> [cpp|py] [list_out]; token totals',40,1),
  ('gen','gen','gen <source> <kdb> [target] [out] [style]; generate code',50,1),
  ('verify','verify','verify <source> <kdb> [target]; process-isolated verify',60,1),
  ('debug','debug','debug <source> <kdb> [target]; semantic/verify trace',70,1),
  ('opt-flow','opt-flow','opt-flow: opt_flow.py --cli <cli> --src <src> --kdb <kdb> --kind <kind> [--name] [--span]',80,1),
  ('tree-flow','tree-flow','tree-flow: tree_flow.py --cli <cli> --src <src> --kdb <kdb> [--kind] [--name]',81,1),
  ('tools','tools','tools: tree_flow/opt_flow/tree_batch_profile/tree_sql_query/sql_lint/sql_schema_check/sqlite_sim/opt_trend/package_class_audit; run --help or docs under doc/code-database',90,1)
ON DUPLICATE KEY UPDATE `command`=VALUES(`command`), `body`=VALUES(`body`),
  `priority`=VALUES(`priority`), `enabled`=VALUES(`enabled`);
