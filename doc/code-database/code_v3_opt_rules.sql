-- code_v3_opt_rules.sql
-- optimizer rule table + seeds for the code package AST optimizer (P61)
-- mysql -uroot -p code < doc/code-database/code_v3_opt_rules.sql

CREATE TABLE IF NOT EXISTS `opt_rule` (
  `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `code` VARCHAR(64) NOT NULL,
  `kind` ENUM('algebraic','control','deadcode') NOT NULL,
  `pattern` VARCHAR(255) NOT NULL DEFAULT '',
  `priority` INT NOT NULL DEFAULT 100,
  `enabled` TINYINT NOT NULL DEFAULT 1,
  `note` VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (`id`),
  UNIQUE KEY `uk_opt_rule_code` (`code`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT INTO `opt_rule` (`code`,`kind`,`pattern`,`priority`,`enabled`,`note`) VALUES
  ('const_fold','algebraic','number OP number','10',1,'fold integer arithmetic/comparison'),
  ('unary_fold','algebraic','- number','20',1,'fold unary minus on literal'),
  ('mul_one','algebraic','x * 1 | 1 * x','30',1,'multiplicative identity'),
  ('add_zero','algebraic','x + 0 | 0 + x | x - 0','31',1,'additive identity'),
  ('mul_zero','algebraic','x * 0 | 0 * x','32',1,'zero multiplication'),
  ('if_const','control','if (number)','40',1,'replace if with taken branch'),
  ('while_zero','control','while (0)','41',1,'remove never-taken loop'),
  ('dead_after_term','deadcode','return/break/continue ...','50',1,'drop unreachable statements')
ON DUPLICATE KEY UPDATE `kind`=VALUES(`kind`), `pattern`=VALUES(`pattern`),
  `priority`=VALUES(`priority`), `enabled`=VALUES(`enabled`), `note`=VALUES(`note`);
