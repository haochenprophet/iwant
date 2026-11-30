-- code_v3_tree_languages.sql
-- multi-language support matrix for Ccode_tree (P75): one row per language
-- family/name_first mirror ai/code-package/validation/knowledge/lang_profile.kdb
-- parser is the code_tree parser kind: indent = Python tokenizer, brace = C-like
-- sample paths are relative to ai/code-package/validation/
CREATE TABLE IF NOT EXISTS `tree_languages` (
  `id` INT UNSIGNED NOT NULL AUTO_INCREMENT,
  `lang` VARCHAR(32) NOT NULL,
  `family` ENUM('brace','indent') NOT NULL,
  `name_first` TINYINT NOT NULL DEFAULT 0,
  `parser` VARCHAR(64) NOT NULL DEFAULT '',
  `tested` TINYINT NOT NULL DEFAULT 1,
  `sample` VARCHAR(255) NOT NULL DEFAULT '',
  `note` VARCHAR(255) NOT NULL DEFAULT '',
  PRIMARY KEY (`id`),
  UNIQUE KEY `uk_tree_languages_lang` (`lang`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

INSERT INTO `tree_languages` (`lang`,`family`,`name_first`,`parser`,`tested`,`sample`,`note`) VALUES
 ('cpp','brace',0,'brace',1,'samples/tree_sample.cpp',''),
 ('java','brace',0,'brace',1,'samples/tree_sample.java',''),
 ('python','indent',0,'indent',1,'samples/tree_sample.py',''),
 ('php','brace',0,'brace',1,'samples/tree_sample.php',''),
 ('javascript','brace',0,'brace',1,'samples/tree_sample.js',''),
 ('go','brace',1,'brace',1,'samples/tree_sample.go','name_first'),
 ('rust','brace',0,'brace',1,'samples/tree_sample.rs',''),
 ('csharp','brace',0,'brace',0,'','profile only')
ON DUPLICATE KEY UPDATE `family`=VALUES(`family`), `name_first`=VALUES(`name_first`),
  `parser`=VALUES(`parser`), `tested`=VALUES(`tested`),
  `sample`=VALUES(`sample`), `note`=VALUES(`note`);
