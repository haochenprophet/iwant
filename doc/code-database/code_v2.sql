-- ============================================================================
-- code_v2.sql — iwant `code` database schema v2 (MySQL 8.0+)
-- 目标：语言/词法/语法/AST/语义/IR/转换/模板/验证/调试 全数据驱动
-- 用法：mysql -uroot -p < code_v2.sql
-- 兼容：旧表保留（见 code_v2_migrate.sql），本脚本只建新表 + 种子
-- ============================================================================

CREATE DATABASE IF NOT EXISTS `code`
	DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci;
USE `code`;
SET NAMES utf8mb4;

-- ---------------------------------------------------------------------------
-- 1. 语言层
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `language` (
	`id`            INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`code`          VARCHAR(32)  NOT NULL COMMENT 'c/cpp/csharp/java/python/javascript/typescript/go/rust/php/ruby/kotlin/swift/sql/shell/lua',
	`name`          VARCHAR(64)  NOT NULL,
	`family`        VARCHAR(32)  NULL COMMENT 'c-like/scripting/jvm/ml/functional/sql/shell',
	`paradigm`      VARCHAR(64)  NULL COMMENT 'procedural/oop/functional/multi',
	`typing`        VARCHAR(32)  NULL COMMENT 'static/dynamic/gradual',
	`memory_model`  VARCHAR(32)  NULL COMMENT 'manual/gc/arc/borrow',
	`exec_model`    VARCHAR(32)  NULL COMMENT 'compiled/interpreted/jit/transpiled',
	`first_year`    SMALLINT     NULL,
	`spec_url`      VARCHAR(255) NULL,
	`status`        VARCHAR(16)  NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_language_code` (`code`)
) ENGINE=InnoDB COMMENT='programming languages';

CREATE TABLE IF NOT EXISTS `language_version` (
	`id`               INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_id`      INT UNSIGNED NOT NULL,
	`version`          VARCHAR(32)  NOT NULL,
	`released_year`    SMALLINT     NULL,
	`spec_url`         VARCHAR(255) NULL,
	`default_encoding` VARCHAR(32)  NOT NULL DEFAULT 'utf-8',
	`eol`              VARCHAR(8)   NOT NULL DEFAULT 'lf',
	`status`           VARCHAR(16)  NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_lang_version` (`language_id`, `version`),
	CONSTRAINT `fk_lv_language` FOREIGN KEY (`language_id`) REFERENCES `language` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `file_ext` (
	`id`                 INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_version_id` INT UNSIGNED NOT NULL,
	`ext`                VARCHAR(16)  NOT NULL,
	`kind`               ENUM('source','header','config','build','doc') NOT NULL DEFAULT 'source',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_file_ext` (`language_version_id`, `ext`, `kind`),
	CONSTRAINT `fk_fe_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `lang_capability` (
	`id`                 INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_version_id` INT UNSIGNED NOT NULL,
	`stage`              ENUM('lex','parse','ast','semantic','ir','transform','generate','verify','debug') NOT NULL,
	`level`              TINYINT UNSIGNED NOT NULL DEFAULT 0 COMMENT '0 none,1 basic,2 good,3 complete,4 production,5 verified',
	`notes`              TEXT NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_cap` (`language_version_id`, `stage`),
	CONSTRAINT `fk_cap_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 2. 词法层
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `token_type` (
	`id`   INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name` VARCHAR(32) NOT NULL,
	`description` VARCHAR(255) NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_token_type_name` (`name`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `token` (
	`id`                 INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_version_id` INT UNSIGNED NOT NULL,
	`name`               VARCHAR(190) NOT NULL,
	`token_type_id`      INT UNSIGNED NOT NULL,
	`pattern`            TEXT NULL COMMENT 'regex; NULL = literal keyword',
	`priority`           INT NOT NULL DEFAULT 100,
	`case_sensitive`     TINYINT(1) NOT NULL DEFAULT 1,
	`reserved`           TINYINT(1) NOT NULL DEFAULT 0,
	`since_version`      VARCHAR(32) NULL,
	`until_version`      VARCHAR(32) NULL,
	`remark`             VARCHAR(255) NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_token` (`language_version_id`, `name`),
	KEY `idx_token_type` (`token_type_id`),
	CONSTRAINT `fk_token_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`),
	CONSTRAINT `fk_token_type` FOREIGN KEY (`token_type_id`) REFERENCES `token_type` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `operator` (
	`id`                 INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_version_id` INT UNSIGNED NOT NULL,
	`symbol`             VARCHAR(64) NOT NULL,
	`arity`              TINYINT UNSIGNED NOT NULL DEFAULT 2 COMMENT '1 unary,2 binary,3 ternary',
	`precedence`         INT NOT NULL DEFAULT 0,
	`associativity`      ENUM('left','right','none') NOT NULL DEFAULT 'left',
	`fixity`             ENUM('prefix','infix','postfix','mixfix') NOT NULL DEFAULT 'infix',
	`overloadable`       TINYINT(1) NOT NULL DEFAULT 0,
	`token_id`           INT UNSIGNED NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_operator` (`language_version_id`, `symbol`, `arity`),
	CONSTRAINT `fk_op_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`),
	CONSTRAINT `fk_op_token` FOREIGN KEY (`token_id`) REFERENCES `token` (`id`)
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 3. 语法 / AST 层
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `grammar_rule` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_version_id`  INT UNSIGNED NOT NULL,
	`name`                VARCHAR(128) NOT NULL,
	`kind`                ENUM('module','declaration','statement','expression','type','pattern','other') NOT NULL DEFAULT 'other',
	`parent_rule_id`      INT UNSIGNED NULL,
	`ebnf`                TEXT NULL,
	`precedence`          INT NOT NULL DEFAULT 0,
	`left_recursive`      TINYINT(1) NOT NULL DEFAULT 0,
	`status`              VARCHAR(16) NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_grammar` (`language_version_id`, `name`),
	CONSTRAINT `fk_gr_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`),
	CONSTRAINT `fk_gr_parent` FOREIGN KEY (`parent_rule_id`) REFERENCES `grammar_rule` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `grammar_alt` (
	`id`          INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`rule_id`     INT UNSIGNED NOT NULL,
	`seq`         INT UNSIGNED NOT NULL,
	`symbol`      VARCHAR(128) NOT NULL COMMENT 'terminal token name or non-terminal rule name',
	`is_terminal` TINYINT(1) NOT NULL DEFAULT 0,
	`min_occurs`  INT NOT NULL DEFAULT 1,
	`max_occurs`  INT NOT NULL DEFAULT 1 COMMENT '-1 = unlimited',
	`separator`   VARCHAR(16) NULL,
	PRIMARY KEY (`id`),
	KEY `idx_grammar_alt` (`rule_id`, `seq`),
	CONSTRAINT `fk_ga_rule` FOREIGN KEY (`rule_id`) REFERENCES `grammar_rule` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `ast_type` (
	`id`             INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`           VARCHAR(64) NOT NULL,
	`category`       ENUM('declaration','statement','expression','type','literal','comment','other') NOT NULL,
	`rule_id`        INT UNSIGNED NULL,
	`payload_schema` JSON NULL COMMENT 'expected attrs keys',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_ast_type` (`name`),
	CONSTRAINT `fk_ast_rule` FOREIGN KEY (`rule_id`) REFERENCES `grammar_rule` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `ast_node` (
	`id`           BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`parse_id`     BIGINT UNSIGNED NOT NULL,
	`ast_type_id`  INT UNSIGNED NOT NULL,
	`parent_id`    BIGINT UNSIGNED NULL,
	`ordinal`      INT NOT NULL DEFAULT 0,
	`token_begin`  INT UNSIGNED NULL,
	`token_end`    INT UNSIGNED NULL,
	`attrs`        JSON NULL,
	PRIMARY KEY (`id`),
	KEY `idx_ast_parse` (`parse_id`, `parent_id`, `ordinal`),
	CONSTRAINT `fk_ast_type` FOREIGN KEY (`ast_type_id`) REFERENCES `ast_type` (`id`)
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 4. 语义层
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `scope` (
	`id`              BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`parse_id`        BIGINT UNSIGNED NOT NULL,
	`parent_scope_id` BIGINT UNSIGNED NULL,
	`kind`            ENUM('module','namespace','class','function','block','loop','type') NOT NULL,
	`name`            VARCHAR(190) NULL,
	`node_id`         BIGINT UNSIGNED NULL,
	PRIMARY KEY (`id`),
	KEY `idx_scope_parse` (`parse_id`, `parent_scope_id`),
	CONSTRAINT `fk_scope_parent` FOREIGN KEY (`parent_scope_id`) REFERENCES `scope` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `symbol` (
	`id`           BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`parse_id`     BIGINT UNSIGNED NOT NULL,
	`name`         VARCHAR(190) NOT NULL,
	`kind`         ENUM('variable','function','method','class','namespace','type','param','field','label','import') NOT NULL,
	`scope_id`     BIGINT UNSIGNED NULL,
	`decl_node_id` BIGINT UNSIGNED NULL,
	`type_id`      INT UNSIGNED NULL,
	`visibility`   VARCHAR(16) NULL,
	`lifetime`     VARCHAR(16) NULL COMMENT 'static/automatic/dynamic/heap',
	PRIMARY KEY (`id`),
	KEY `idx_symbol_parse` (`parse_id`, `name`),
	CONSTRAINT `fk_symbol_scope` FOREIGN KEY (`scope_id`) REFERENCES `scope` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `type_def` (
	`id`                 INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_version_id` INT UNSIGNED NOT NULL,
	`name`               VARCHAR(190) NOT NULL,
	`category`           ENUM('primitive','composite','generic','function','pointer','reference','alias') NOT NULL,
	`layout`             JSON NULL COMMENT 'size/align/fields',
	`parent_type_id`     INT UNSIGNED NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_type_def` (`language_version_id`, `name`),
	CONSTRAINT `fk_td_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `semantic_rule` (
	`id`                 INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_version_id` INT UNSIGNED NOT NULL,
	`name`               VARCHAR(190) NOT NULL,
	`stage`              ENUM('resolve','typecheck','definite_assignment','borrow','lifetime','const','control_flow') NOT NULL,
	`severity`           ENUM('info','warning','error','fatal') NOT NULL DEFAULT 'error',
	`expr`               TEXT NULL COMMENT 'rule expression / condition',
	`message`            TEXT NOT NULL,
	`fix_hint`           TEXT NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_semantic_rule` (`language_version_id`, `name`),
	CONSTRAINT `fk_sr_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `semantic_diag` (
	`id`          BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`parse_id`    BIGINT UNSIGNED NOT NULL,
	`rule_id`     INT UNSIGNED NULL,
	`node_id`     BIGINT UNSIGNED NULL,
	`severity`    ENUM('info','warning','error','fatal') NOT NULL,
	`message`     TEXT NOT NULL,
	`line_no`     INT UNSIGNED NULL,
	`col_no`      INT UNSIGNED NULL,
	PRIMARY KEY (`id`),
	KEY `idx_diag_parse` (`parse_id`, `severity`, `line_no`)
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 5. 项目 / 解析
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `project` (
	`id`                 INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`               VARCHAR(190) NOT NULL,
	`root_url`           VARCHAR(1024) NULL,
	`build_system`       VARCHAR(32) NULL COMMENT 'make/cmake/msbuild/cargo/go/pip/...',
	`language_version_id` INT UNSIGNED NULL,
	`status`             VARCHAR(16) NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_project_name` (`name`),
	CONSTRAINT `fk_project_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `source_file` (
	`id`                 BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`project_id`         INT UNSIGNED NULL,
	`path`               VARCHAR(1024) NOT NULL,
	`language_version_id` INT UNSIGNED NULL,
	`sha256`             CHAR(64) NULL,
	`bytes`              BIGINT UNSIGNED NULL,
	`lines`              INT UNSIGNED NULL,
	`encoding`           VARCHAR(32) NULL,
	`parse_status`       VARCHAR(16) NOT NULL DEFAULT 'pending',
	`updated_at`         DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_source_path` (`project_id`, `path`(191)) /* MySQL 8 InnoDB: 191*4=764 < 3072-byte index limit */,
	KEY `idx_source_sha` (`sha256`),
	CONSTRAINT `fk_sf_project` FOREIGN KEY (`project_id`) REFERENCES `project` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `parse` (
	`id`             BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`source_file_id` BIGINT UNSIGNED NOT NULL,
	`parser_version` VARCHAR(32) NOT NULL DEFAULT 'v2',
	`ast_root_id`    BIGINT UNSIGNED NULL,
	`status`         ENUM('ok','partial','failed') NOT NULL DEFAULT 'ok',
	`error_count`    INT UNSIGNED NOT NULL DEFAULT 0,
	`duration_ms`    INT UNSIGNED NULL,
	`created_at`     DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY (`id`),
	KEY `idx_parse_file` (`source_file_id`, `created_at`),
	CONSTRAINT `fk_parse_file` FOREIGN KEY (`source_file_id`) REFERENCES `source_file` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `program` (
	`id`           BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`parse_id`     BIGINT UNSIGNED NOT NULL,
	`entry_ir_id`  BIGINT UNSIGNED NULL,
	`status`       VARCHAR(16) NOT NULL DEFAULT 'ok',
	`created_at`   DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_program_parse` (`parse_id`),
	CONSTRAINT `fk_program_parse` FOREIGN KEY (`parse_id`) REFERENCES `parse` (`id`)
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 6. IR / 转换 / 模板
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `ir_op` (
	`id`         INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`       VARCHAR(64) NOT NULL,
	`category`   ENUM('literal','ref','assign','binary','unary','call','member','index','cast','control','return','exception','comment','module','decl') NOT NULL,
	`arity`      TINYINT UNSIGNED NOT NULL DEFAULT 0,
	`semantics`  VARCHAR(255) NULL,
	`remark`     VARCHAR(255) NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_ir_op` (`name`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `ir_node` (
	`id`         BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`program_id` BIGINT UNSIGNED NOT NULL,
	`op_id`      INT UNSIGNED NOT NULL,
	`parent_id`  BIGINT UNSIGNED NULL,
	`ordinal`    INT NOT NULL DEFAULT 0,
	`args`       JSON NULL,
	`type_id`    INT UNSIGNED NULL,
	`node_id`    BIGINT UNSIGNED NULL COMMENT 'source ast_node',
	PRIMARY KEY (`id`),
	KEY `idx_ir_program` (`program_id`, `parent_id`, `ordinal`),
	CONSTRAINT `fk_ir_program` FOREIGN KEY (`program_id`) REFERENCES `program` (`id`) ON DELETE CASCADE,
	CONSTRAINT `fk_ir_op` FOREIGN KEY (`op_id`) REFERENCES `ir_op` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `transform_rule` (
	`id`                   INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`                 VARCHAR(190) NOT NULL,
	`src_lang_version_id`  INT UNSIGNED NULL,
	`dst_lang_version_id`  INT UNSIGNED NULL,
	`kind`                 ENUM('syntax','semantic','idiom','api') NOT NULL DEFAULT 'syntax',
	`src_pattern`          TEXT NULL COMMENT 'IR/AST pattern',
	`dst_template`         TEXT NULL,
	`constraints`          JSON NULL,
	`confidence`           TINYINT UNSIGNED NOT NULL DEFAULT 80,
	`status`               VARCHAR(16) NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_transform` (`name`),
	CONSTRAINT `fk_tr_src` FOREIGN KEY (`src_lang_version_id`) REFERENCES `language_version` (`id`),
	CONSTRAINT `fk_tr_dst` FOREIGN KEY (`dst_lang_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `construct_map` (
	`id`           INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`src_language` VARCHAR(32) NOT NULL,
	`dst_language` VARCHAR(32) NOT NULL,
	`src_construct` VARCHAR(128) NOT NULL,
	`dst_construct` VARCHAR(128) NOT NULL,
	`confidence`   TINYINT UNSIGNED NOT NULL DEFAULT 80,
	`notes`        VARCHAR(255) NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_construct` (`src_language`, `dst_language`, `src_construct`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `code_template` (
	`id`                 INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_version_id` INT UNSIGNED NULL,
	`name`               VARCHAR(190) NOT NULL,
	`kind`               ENUM('file','module','class','function','statement','expression','test') NOT NULL DEFAULT 'statement',
	`body`               TEXT NOT NULL,
	`placeholders`       JSON NULL COMMENT '["name","body",...]',
	`priority`           INT NOT NULL DEFAULT 100,
	`status`             VARCHAR(16) NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_template` (`language_version_id`, `name`),
	CONSTRAINT `fk_template_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `gen_rule` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`ir_op_id`            INT UNSIGNED NOT NULL,
	`language_version_id` INT UNSIGNED NOT NULL,
	`template_id`         INT UNSIGNED NOT NULL,
	`priority`            INT NOT NULL DEFAULT 100,
	`condition`           VARCHAR(255) NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_gen_rule` (`ir_op_id`, `language_version_id`, `template_id`),
	CONSTRAINT `fk_gen_op` FOREIGN KEY (`ir_op_id`) REFERENCES `ir_op` (`id`),
	CONSTRAINT `fk_gen_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`),
	CONSTRAINT `fk_gen_template` FOREIGN KEY (`template_id`) REFERENCES `code_template` (`id`)
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 7. 验证 / 调试
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `verify_suite` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`                VARCHAR(190) NOT NULL,
	`kind`                ENUM('syntax','compile','run','roundtrip','diff','lint') NOT NULL,
	`language_version_id` INT UNSIGNED NOT NULL,
	`cmd`                 VARCHAR(1024) NOT NULL COMMENT 'command template with {input}/{output}',
	`expected`            VARCHAR(255) NULL,
	`timeout_ms`          INT UNSIGNED NOT NULL DEFAULT 30000,
	`sandbox`             VARCHAR(64) NULL COMMENT 'none/docker/firejail/wasm',
	`status`              VARCHAR(16) NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_verify_suite` (`name`),
	CONSTRAINT `fk_vs_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `verify_case` (
	`id`            INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`suite_id`      INT UNSIGNED NOT NULL,
	`name`          VARCHAR(190) NOT NULL,
	`input_file_id` BIGINT UNSIGNED NULL,
	`expected`      TEXT NULL,
	`status`        VARCHAR(16) NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_verify_case` (`suite_id`, `name`),
	CONSTRAINT `fk_vc_suite` FOREIGN KEY (`suite_id`) REFERENCES `verify_suite` (`id`),
	CONSTRAINT `fk_vc_file` FOREIGN KEY (`input_file_id`) REFERENCES `source_file` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `verify_run` (
	`id`          BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`case_id`     INT UNSIGNED NOT NULL,
	`status`      ENUM('pass','fail','error','timeout','skip') NOT NULL,
	`exit_code`   INT NULL,
	`stdout`      MEDIUMTEXT NULL,
	`stderr`      MEDIUMTEXT NULL,
	`duration_ms` INT UNSIGNED NULL,
	`diff`        MEDIUMTEXT NULL,
	`created_at`  DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY (`id`),
	KEY `idx_run_case` (`case_id`, `created_at`),
	CONSTRAINT `fk_vr_case` FOREIGN KEY (`case_id`) REFERENCES `verify_case` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `debug_session` (
	`id`                  BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`source_file_id`      BIGINT UNSIGNED NOT NULL,
	`language_version_id` INT UNSIGNED NULL,
	`cmd`                 VARCHAR(1024) NULL,
	`adapter`             VARCHAR(32) NULL COMMENT 'dap/gdb/lldb/pdb/debugpy/node/java',
	`breakpoints`         JSON NULL,
	`status`              ENUM('starting','running','stopped','ended','failed') NOT NULL DEFAULT 'starting',
	`started_at`          DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	`ended_at`            DATETIME NULL,
	PRIMARY KEY (`id`),
	KEY `idx_debug_file` (`source_file_id`, `started_at`),
	CONSTRAINT `fk_ds_file` FOREIGN KEY (`source_file_id`) REFERENCES `source_file` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `debug_event` (
	`id`         BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`session_id` BIGINT UNSIGNED NOT NULL,
	`seq`        INT UNSIGNED NOT NULL,
	`kind`       ENUM('break','step','var','stack','exception','output','thread','exit') NOT NULL,
	`payload`    JSON NULL,
	`created_at` DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_debug_event` (`session_id`, `seq`),
	CONSTRAINT `fk_de_session` FOREIGN KEY (`session_id`) REFERENCES `debug_session` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 8. 兼容 / 治理
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `string` (
	`idstring` INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`     VARCHAR(190) NOT NULL,
	`value`    TEXT NOT NULL,
	`lang`     VARCHAR(16) NOT NULL DEFAULT 'en',
	`when`     DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	`who`      VARCHAR(64) NULL,
	`where`    VARCHAR(255) NULL,
	`remark`   VARCHAR(255) NULL,
	PRIMARY KEY (`idstring`),
	UNIQUE KEY `uk_string` (`name`, `lang`)
) ENGINE=InnoDB COMMENT='i18n text (kept from legacy)';

CREATE TABLE IF NOT EXISTS `schema_meta` (
	`id`         INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`version`    VARCHAR(32) NOT NULL,
	`applied_at` DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	`checksum`   CHAR(64) NULL,
	PRIMARY KEY (`id`),
	UNIQUE KEY `uk_schema_version` (`version`)
) ENGINE=InnoDB;

INSERT INTO `schema_meta` (`version`) VALUES ('v2.0.0')
ON DUPLICATE KEY UPDATE `version`=VALUES(`version`);

-- ============================================================================
-- 种子数据：16 门主流语言
-- ============================================================================
INSERT INTO `language` (`id`,`code`,`name`,`family`,`paradigm`,`typing`,`memory_model`,`exec_model`,`first_year`) VALUES
	(1,'c','C','c-like','procedural','static','manual','compiled',1972),
	(2,'cpp','C++','c-like','multi','static','manual','compiled',1985),
	(3,'csharp','C#','c-like','multi','static','gc','jit',2000),
	(4,'java','Java','jvm','oop','static','gc','jit',1995),
	(5,'python','Python','scripting','multi','dynamic','gc','interpreted',1991),
	(6,'javascript','JavaScript','scripting','multi','dynamic','gc','jit',1995),
	(7,'typescript','TypeScript','scripting','multi','gradual','gc','transpiled',2012),
	(8,'go','Go','c-like','multi','static','gc','compiled',2009),
	(9,'rust','Rust','ml','multi','static','borrow','compiled',2010),
	(10,'php','PHP','scripting','multi','dynamic','gc','interpreted',1995),
	(11,'ruby','Ruby','scripting','multi','dynamic','gc','interpreted',1995),
	(12,'kotlin','Kotlin','jvm','multi','static','gc','jit',2011),
	(13,'swift','Swift','ml','multi','static','arc','compiled',2014),
	(14,'sql','SQL','sql','declarative','static','n/a','interpreted',1974),
	(15,'shell','Shell','shell','scripting','dynamic','none','interpreted',1971),
	(16,'lua','Lua','scripting','multi','dynamic','gc','interpreted',1993)
ON DUPLICATE KEY UPDATE `code`=VALUES(`code`);

INSERT INTO `language_version` (`id`,`language_id`,`version`,`released_year`) VALUES
	(1,1,'c17',2018),(2,2,'cpp17',2017),(3,2,'cpp20',2020),(4,3,'csharp12',2023),
	(5,4,'java17',2021),(6,5,'python3.11',2022),(7,6,'es2023',2023),(8,7,'ts5',2023),
	(9,8,'go1.22',2024),(10,9,'rust1.75',2023),(11,10,'php8.3',2023),(12,11,'ruby3.2',2022),
	(13,12,'kotlin1.9',2023),(14,13,'swift5.9',2023),(15,14,'sql2016',2016),
	(16,15,'posix',2008),(17,16,'lua5.4',2020)
ON DUPLICATE KEY UPDATE `version`=VALUES(`version`);

INSERT INTO `file_ext` (`language_version_id`,`ext`,`kind`) VALUES
	(1,'c','source'),(1,'h','header'),(2,'cpp','source'),(2,'hpp','header'),(2,'h','header'),
	(4,'cs','source'),(5,'java','source'),(6,'py','source'),(7,'js','source'),(8,'ts','source'),
	(9,'go','source'),(10,'rs','source'),(11,'php','source'),(12,'rb','source'),
	(13,'kt','source'),(14,'swift','source'),(15,'sql','source'),(16,'sh','source'),(17,'lua','source')
ON DUPLICATE KEY UPDATE `ext`=VALUES(`ext`);

INSERT INTO `token_type` (`id`,`name`,`description`) VALUES
	(1,'identifier','names'),(2,'keyword','reserved words'),(3,'literal','numbers/strings/chars'),
	(4,'operator','operators'),(5,'punctuator','separators'),
	(6,'comment','line/block comments'),(7,'whitespace','spaces/newlines'),
	(8,'preprocessor','# directives'),(9,'annotation','@ decorators/attributes'),
	(10,'directive','non-preprocessor directives')
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

-- 能力矩阵：4 门先行语言（其余默认 L0）
INSERT INTO `lang_capability` (`language_version_id`,`stage`,`level`,`notes`) VALUES
	(2,'lex',4,'C-preprocessor aware'),(2,'parse',3,'C++ subset'),(2,'ast',3,''),
	(2,'semantic',2,'name/type basic'),(2,'ir',2,''),(2,'transform',1,''),(2,'generate',2,''),(2,'verify',3,'g++'),
	(2,'debug',2,'gdb'),
	(6,'lex',4,'indent aware'),(6,'parse',4,'PEG/reference'),(6,'ast',4,''),
	(6,'semantic',3,'scope/type inference'),(6,'ir',3,''),(6,'transform',2,''),(6,'generate',3,''),(6,'verify',4,'py_compile+pytest'),
	(6,'debug',3,'debugpy'),
	(9,'lex',3,''),(9,'parse',3,''),(9,'ast',3,''),(9,'semantic',2,''),(9,'ir',2,''),(9,'transform',1,''),(9,'generate',2,''),(9,'verify',3,'go vet'),(9,'debug',2,'delve'),
	(7,'lex',3,''),(7,'parse',2,''),(7,'ast',2,''),(7,'semantic',2,''),(7,'ir',1,''),(7,'transform',1,''),(7,'generate',2,''),(7,'verify',2,'node --check'),(7,'debug',2,'inspector')
ON DUPLICATE KEY UPDATE `level`=VALUES(`level`);

-- 运算符（C++17，Pratt 优先级）
INSERT INTO `operator` (`language_version_id`,`symbol`,`arity`,`precedence`,`associativity`,`fixity`,`overloadable`) VALUES
	(2,'::',2,17,'left','infix',1),(2,'[]',2,16,'left','mixfix',1),(2,'()',2,16,'left','mixfix',1),
	(2,'.',2,16,'left','infix',1),(2,'->',2,16,'left','infix',1),(2,'++',1,15,'left','postfix',1),
	(2,'--',1,15,'left','postfix',1),(2,'!',1,14,'right','prefix',1),(2,'~',1,14,'right','prefix',1),
	(2,'*',2,13,'left','infix',1),(2,'/',2,13,'left','infix',1),(2,'%',2,13,'left','infix',1),
	(2,'+',2,12,'left','infix',1),(2,'-',2,12,'left','infix',1),(2,'<<',2,11,'left','infix',1),
	(2,'<',2,9,'left','infix',1),(2,'==',2,8,'left','infix',1),(2,'&&',2,4,'left','infix',1),
	(2,'||',2,3,'left','infix',1),(2,'=',2,2,'right','infix',1),(2,'?:',3,1,'right','mixfix',0)
ON DUPLICATE KEY UPDATE `precedence`=VALUES(`precedence`);

-- 词法种子（每语言少量示例；完整词表后续批量导入）
INSERT INTO `token` (`language_version_id`,`name`,`token_type_id`,`pattern`,`priority`,`reserved`) VALUES
	(2,'int',2,NULL,100,1),(2,'return',2,NULL,100,1),(2,'class',2,NULL,100,1),(2,'if',2,NULL,100,1),(2,'else',2,NULL,100,1),
	(2,'while',2,NULL,100,1),(2,'for',2,NULL,100,1),(2,'true',3,NULL,100,1),(2,'false',3,NULL,100,1),
	(2,'identifier',1,'[A-Za-z_][A-Za-z0-9_]*',10,0),(2,'number',3,'[0-9]+(\\.[0-9]+)?',20,0),
	(2,'string',3,'"(\\\\.|[^"\\\\])*"',20,0),(2,'line_comment',6,'//[^\\n]*',5,0),(2,'block_comment',6,'/\\*.*?\\*/',5,0),
	(6,'def',2,NULL,100,1),(6,'class',2,NULL,100,1),(6,'return',2,NULL,100,1),(6,'if',2,NULL,100,1),(6,'else',2,NULL,100,1),
	(6,'for',2,NULL,100,1),(6,'while',2,NULL,100,1),(6,'import',2,NULL,100,1),(6,'from',2,NULL,100,1),
	(6,'identifier',1,'[A-Za-z_][A-Za-z0-9_]*',10,0),(6,'number',3,'[0-9]+(\\.[0-9]+)?',20,0),
	(6,'string',3,'"([^"\\\\]|\\\\.)*"|''([^''\\\\]|\\\\.)*''',20,0),(6,'comment',6,'#[^\\n]*',5,0),
	(6,'indent',7,'^[ \\t]+',1,0)
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

-- 语法种子：C++17 if 语句、Python if 语句
INSERT INTO `grammar_rule` (`id`,`language_version_id`,`name`,`kind`,`ebnf`) VALUES
	(1,2,'if_statement','statement','if ( condition ) statement [ else statement ]'),
	(2,6,'if_statement','statement','if condition : block [elif condition : block]* [else : block]')
ON DUPLICATE KEY UPDATE `ebnf`=VALUES(`ebnf`);

INSERT INTO `grammar_alt` (`rule_id`,`seq`,`symbol`,`is_terminal`,`min_occurs`,`max_occurs`) VALUES
	(1,1,'if',1,1,1),(1,2,'(',1,1,1),(1,3,'expression',0,1,1),(1,4,')',1,1,1),
	(1,5,'statement',0,1,1),(1,6,'else',1,0,1),(1,7,'statement',0,0,1),
	(2,1,'if',1,1,1),(2,2,'expression',0,1,1),(2,3,':',1,1,1),(2,4,'block',0,1,1),
	(2,5,'elif',1,0,-1),(2,6,'else',1,0,1),(2,7,'block',0,0,1)
ON DUPLICATE KEY UPDATE `seq`=VALUES(`seq`);

INSERT INTO `ast_type` (`id`,`name`,`category`,`rule_id`) VALUES
	(1,'TranslationUnit','declaration',NULL),(2,'FunctionDecl','declaration',NULL),
	(3,'ClassDecl','declaration',NULL),(4,'IfStmt','statement',1),(5,'ForStmt','statement',NULL),
	(6,'WhileStmt','statement',NULL),(7,'Block','statement',NULL),(8,'BinaryExpr','expression',NULL),
	(9,'CallExpr','expression',NULL),(10,'Identifier','expression',NULL),(11,'Literal','literal',NULL),
	(12,'Comment','comment',NULL),(13,'IfStmtPy','statement',2)
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

INSERT INTO `type_def` (`language_version_id`,`name`,`category`,`layout`) VALUES
	(2,'int','primitive',JSON_OBJECT('size',4,'align',4)),
	(2,'long','primitive',JSON_OBJECT('size',8,'align',8)),
	(2,'double','primitive',JSON_OBJECT('size',8,'align',8)),
	(2,'bool','primitive',JSON_OBJECT('size',1,'align',1)),
	(2,'void','primitive',JSON_OBJECT('size',0,'align',1)),
	(6,'int','primitive',JSON_OBJECT('unbounded',true)),
	(6,'str','primitive',JSON_OBJECT('unbounded',true)),
	(6,'list','composite',JSON_OBJECT('generic',true))
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

INSERT INTO `semantic_rule` (`language_version_id`,`name`,`stage`,`severity`,`expr`,`message`,`fix_hint`) VALUES
	(2,'undeclared_identifier','resolve','error','symbol(name) IS NULL','use of undeclared identifier','declare it or include the header'),
	(2,'type_mismatch','typecheck','error','lhs.type != rhs.type','type mismatch in assignment','cast or convert explicitly'),
	(2,'missing_return','control_flow','warning','non_void_function_has_no_return','no return in non-void function','add a return'),
	(6,'undefined_name','resolve','error','symbol(name) IS NULL','name is not defined','define it or import it'),
	(6,'unreachable_code','control_flow','warning','stmt after return/raise','unreachable code','remove it')
ON DUPLICATE KEY UPDATE `message`=VALUES(`message`);

-- IR 指令集
INSERT INTO `ir_op` (`id`,`name`,`category`,`arity`,`semantics`) VALUES
	(1,'const','literal',0,'constant value'),(2,'var','ref',0,'variable reference'),
	(3,'assign','assign',2,'target := value'),(4,'binop','binary',3,'lhs op rhs'),
	(5,'unop','unary',2,'op value'),(6,'call','call',2,'callee args'),
	(7,'member','member',2,'object field'),(8,'index','index',2,'container index'),
	(9,'cast','cast',2,'value to type'),(10,'if','control',3,'cond then else'),
	(11,'while','control',2,'cond body'),(12,'for','control',4,'init cond step body'),
	(13,'break','control',0,'break loop'),(14,'continue','control',0,'continue loop'),
	(15,'return','return',1,'return value'),(16,'throw','exception',1,'raise exception'),
	(17,'try','exception',2,'body handlers'),(18,'decl','decl',2,'declare symbol'),
	(19,'func','decl',3,'function name params body'),(20,'class','decl',3,'class name bases members'),
	(21,'comment','comment',1,'comment text'),(22,'module','module',1,'module/translation unit'),
	(23,'import','decl',1,'import module'),(24,'set','ref',1,'set/collection literal')
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

-- 模板 + 生成规则
INSERT INTO `code_template` (`id`,`language_version_id`,`name`,`kind`,`body`,`placeholders`) VALUES
	(1,2,'if_stmt','statement','if ({{cond}}) {\n{{then}}\n}',JSON_ARRAY('cond','then')),
	(2,2,'while_stmt','statement','while ({{cond}}) {\n{{body}}\n}',JSON_ARRAY('cond','body')),
	(3,2,'func_def','function','{{ret}} {{name}}({{params}}) {\n{{body}}\n}',JSON_ARRAY('ret','name','params','body')),
	(4,6,'if_stmt','statement','if {{cond}}:\n{{body}}',JSON_ARRAY('cond','body')),
	(5,6,'func_def','function','def {{name}}({{params}}):\n{{body}}',JSON_ARRAY('name','params','body')),
	(6,9,'if_stmt','statement','if {{cond}} {\n{{body}}\n}',JSON_ARRAY('cond','body')),
	(7,16,'echo','statement','echo "{{text}}"',JSON_ARRAY('text'))
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

INSERT INTO `gen_rule` (`ir_op_id`,`language_version_id`,`template_id`,`priority`) VALUES
	(10,2,1,100),(11,2,2,100),(19,2,3,100),
	(10,6,4,100),(19,6,5,100),
	(10,9,6,100)
ON DUPLICATE KEY UPDATE `priority`=VALUES(`priority`);

-- 构造级映射种子（非 IR 的惯用法提示）
INSERT INTO `construct_map` (`src_language`,`dst_language`,`src_construct`,`dst_construct`,`confidence`,`notes`) VALUES
	('cpp','go','std::vector<T>','[]T',90,'slice'),
	('cpp','go','std::map<K,V>','map[K]V',90,'map'),
	('python','javascript','list','Array',95,''),
	('python','javascript','dict','Object',85,'Map for non-string keys'),
	('java','csharp','ArrayList<T>','List<T>',90,''),
	('cpp','rust','std::string','String',80,'ownership differs')
ON DUPLICATE KEY UPDATE `dst_construct`=VALUES(`dst_construct`);

-- 验证套件种子
INSERT INTO `verify_suite` (`id`,`name`,`kind`,`language_version_id`,`cmd`,`timeout_ms`) VALUES
	(1,'c-syntax','syntax',1,'gcc -fsyntax-only {input}',15000),
	(2,'cpp-syntax','syntax',2,'g++ -std=c++17 -fsyntax-only {input}',15000),
	(3,'python-compile','syntax',6,'python -m py_compile {input}',15000),
	(4,'go-vet','lint',9,'go vet {input}',30000),
	(5,'node-check','syntax',7,'node --check {input}',15000)
ON DUPLICATE KEY UPDATE `cmd`=VALUES(`cmd`);

-- 调试适配器种子（写入 session 时选择）
INSERT INTO `string` (`name`,`value`,`lang`) VALUES
	('debug_adapter_c','gdb','en'),('debug_adapter_cpp','gdb','en'),
	('debug_adapter_python','debugpy','en'),('debug_adapter_java','java -agentlib:jdwp','en'),
	('debug_adapter_node','node --inspect','en'),('debug_adapter_go','dlv dap','en')
ON DUPLICATE KEY UPDATE `value`=VALUES(`value`);
