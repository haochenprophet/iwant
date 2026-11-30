-- ============================================================================
-- code_v3_selfgen.sql — iwant `code` database schema v3: self-generation knowledge
-- 前置：code_v2.sql（33 表）；本脚本新增 28 表，总计 61 表
-- 用法：mysql -uroot -p < code_v3_selfgen.sql
-- ============================================================================
USE `code`;
SET NAMES utf8mb4;

-- ---------------------------------------------------------------------------
-- 1. 范式知识（3）
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `paradigm` (
	`id`    INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`  VARCHAR(64) NOT NULL,
	`kind`  ENUM('oop','functional','procedural','declarative','concurrent','logic','other') NOT NULL,
	`description` TEXT NULL,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_paradigm` (`name`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `paradigm_feature` (
	`id`         INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`paradigm_id` INT UNSIGNED NOT NULL,
	`name`       VARCHAR(128) NOT NULL,
	`description` TEXT NULL,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_paradigm_feature` (`paradigm_id`,`name`),
	CONSTRAINT `fk_pf_paradigm` FOREIGN KEY (`paradigm_id`) REFERENCES `paradigm` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `lang_paradigm` (
	`id`          INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`language_id` INT UNSIGNED NOT NULL,
	`paradigm_id` INT UNSIGNED NOT NULL,
	`support`     ENUM('full','partial','emulated','none') NOT NULL DEFAULT 'partial',
	PRIMARY KEY (`id`), UNIQUE KEY `uk_lang_paradigm` (`language_id`,`paradigm_id`),
	CONSTRAINT `fk_lp_lang` FOREIGN KEY (`language_id`) REFERENCES `language` (`id`) ON DELETE CASCADE,
	CONSTRAINT `fk_lp_paradigm` FOREIGN KEY (`paradigm_id`) REFERENCES `paradigm` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 2. 模式 / 惯用法（5）
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `pattern` (
	`id`       INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`     VARCHAR(128) NOT NULL,
	`category` ENUM('creational','structural','behavioral','concurrency','idiom','other') NOT NULL,
	`intent`   TEXT NULL,
	`forces`   JSON NULL COMMENT 'trade-offs / when to use',
	PRIMARY KEY (`id`), UNIQUE KEY `uk_pattern` (`name`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `pattern_role` (
	`id`         INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`pattern_id` INT UNSIGNED NOT NULL,
	`role_name`  VARCHAR(64) NOT NULL,
	`role_kind`  ENUM('type','function','module','variable','relationship') NOT NULL,
	`cardinality` VARCHAR(16) NOT NULL DEFAULT '1',
	PRIMARY KEY (`id`), UNIQUE KEY `uk_pattern_role` (`pattern_id`,`role_name`),
	CONSTRAINT `fk_pr_pattern` FOREIGN KEY (`pattern_id`) REFERENCES `pattern` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `pattern_impl` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`pattern_id`          INT UNSIGNED NOT NULL,
	`language_version_id` INT UNSIGNED NOT NULL,
	`skeleton_template`   TEXT NOT NULL,
	`notes`               TEXT NULL,
	`confidence`          TINYINT UNSIGNED NOT NULL DEFAULT 80,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_pattern_impl` (`pattern_id`,`language_version_id`),
	CONSTRAINT `fk_pi_pattern` FOREIGN KEY (`pattern_id`) REFERENCES `pattern` (`id`) ON DELETE CASCADE,
	CONSTRAINT `fk_pi_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `idiom` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`                VARCHAR(128) NOT NULL,
	`language_version_id` INT UNSIGNED NOT NULL,
	`before_form`         TEXT NULL,
	`after_form`          TEXT NOT NULL,
	`rationale`           TEXT NULL,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_idiom` (`language_version_id`,`name`),
	CONSTRAINT `fk_idiom_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `idiom_example` (
	`id`        INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`idiom_id`  INT UNSIGNED NOT NULL,
	`before_code` TEXT NULL,
	`after_code`  TEXT NOT NULL,
	`source_url`  VARCHAR(255) NULL,
	PRIMARY KEY (`id`),
	CONSTRAINT `fk_ie_idiom` FOREIGN KEY (`idiom_id`) REFERENCES `idiom` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 3. API / 库知识（5）
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `library` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`                VARCHAR(128) NOT NULL,
	`language_version_id` INT UNSIGNED NOT NULL,
	`kind`                ENUM('std','core','third_party','internal') NOT NULL DEFAULT 'third_party',
	`version`             VARCHAR(32) NULL,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_library` (`language_version_id`,`name`),
	CONSTRAINT `fk_lib_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `api_symbol` (
	`id`         INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`library_id` INT UNSIGNED NOT NULL,
	`name`       VARCHAR(190) NOT NULL,
	`kind`       ENUM('class','function','method','macro','type','constant','namespace') NOT NULL,
	`namespace`  VARCHAR(190) NULL,
	`since_version` VARCHAR(32) NULL,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_api_symbol` (`library_id`,`name`,`kind`),
	CONSTRAINT `fk_as_lib` FOREIGN KEY (`library_id`) REFERENCES `library` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `api_signature` (
	`id`         INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`symbol_id`  INT UNSIGNED NOT NULL,
	`params`     JSON NULL,
	`returns`    VARCHAR(255) NULL,
	`template_params` JSON NULL,
	`throws`     JSON NULL,
	PRIMARY KEY (`id`),
	CONSTRAINT `fk_asig_symbol` FOREIGN KEY (`symbol_id`) REFERENCES `api_symbol` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `api_example` (
	`id`      INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`symbol_id` INT UNSIGNED NOT NULL,
	`code`    TEXT NOT NULL,
	`verified` TINYINT(1) NOT NULL DEFAULT 0,
	PRIMARY KEY (`id`),
	CONSTRAINT `fk_ae_symbol` FOREIGN KEY (`symbol_id`) REFERENCES `api_symbol` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `api_map` (
	`id`            INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`src_symbol_id` INT UNSIGNED NOT NULL,
	`dst_symbol_id` INT UNSIGNED NOT NULL,
	`mapping_kind`  ENUM('equivalent','analogous','manual') NOT NULL DEFAULT 'analogous',
	`confidence`    TINYINT UNSIGNED NOT NULL DEFAULT 70,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_api_map` (`src_symbol_id`,`dst_symbol_id`),
	CONSTRAINT `fk_am_src` FOREIGN KEY (`src_symbol_id`) REFERENCES `api_symbol` (`id`) ON DELETE CASCADE,
	CONSTRAINT `fk_am_dst` FOREIGN KEY (`dst_symbol_id`) REFERENCES `api_symbol` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 4. 需求 / 验收（4）
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `requirement` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`title`               VARCHAR(255) NOT NULL,
	`text`                TEXT NOT NULL,
	`language_version_id` INT UNSIGNED NULL,
	`project_id`          INT UNSIGNED NULL,
	`priority`            TINYINT UNSIGNED NOT NULL DEFAULT 50,
	`status`              ENUM('draft','planned','generated','verified','accepted','rejected') NOT NULL DEFAULT 'draft',
	PRIMARY KEY (`id`),
	CONSTRAINT `fk_req_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`),
	CONSTRAINT `fk_req_project` FOREIGN KEY (`project_id`) REFERENCES `project` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `requirement_item` (
	`id`             INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`requirement_id` INT UNSIGNED NOT NULL,
	`seq`            INT UNSIGNED NOT NULL,
	`kind`           ENUM('function','performance','interface','quality','constraint') NOT NULL,
	`text`           TEXT NOT NULL,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_req_item` (`requirement_id`,`seq`),
	CONSTRAINT `fk_ri_req` FOREIGN KEY (`requirement_id`) REFERENCES `requirement` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `acceptance_criterion` (
	`id`      INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`item_id` INT UNSIGNED NOT NULL,
	`kind`    ENUM('compile','run','output','static','review') NOT NULL,
	`expr`    TEXT NOT NULL,
	`expected` VARCHAR(1024) NULL,
	PRIMARY KEY (`id`),
	CONSTRAINT `fk_ac_item` FOREIGN KEY (`item_id`) REFERENCES `requirement_item` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `spec_constraint` (
	`id`             INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`requirement_id` INT UNSIGNED NOT NULL,
	`name`           VARCHAR(128) NOT NULL,
	`kind`           ENUM('api','perf','security','style','dependency') NOT NULL,
	`expr`           TEXT NOT NULL,
	PRIMARY KEY (`id`),
	CONSTRAINT `fk_sc_req` FOREIGN KEY (`requirement_id`) REFERENCES `requirement` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 5. 蓝图 / 配方（6）
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `blueprint` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`                VARCHAR(190) NOT NULL,
	`kind`                ENUM('cli_command','worker','module','project','test') NOT NULL,
	`language_version_id` INT UNSIGNED NULL,
	`description`         TEXT NULL,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_blueprint` (`name`),
	CONSTRAINT `fk_bp_lv` FOREIGN KEY (`language_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `blueprint_module` (
	`id`            INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`blueprint_id`  INT UNSIGNED NOT NULL,
	`seq`           INT UNSIGNED NOT NULL,
	`module_name`   VARCHAR(128) NOT NULL,
	`artifact_kind` ENUM('header','source','table','registration','test','doc') NOT NULL,
	`required`      TINYINT(1) NOT NULL DEFAULT 1,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_bp_module` (`blueprint_id`,`seq`),
	CONSTRAINT `fk_bm_bp` FOREIGN KEY (`blueprint_id`) REFERENCES `blueprint` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `recipe` (
	`id`                  INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`name`                VARCHAR(190) NOT NULL,
	`blueprint_id`        INT UNSIGNED NOT NULL,
	`src_lang_version_id` INT UNSIGNED NULL,
	`dst_lang_version_id` INT UNSIGNED NULL,
	`success_count`       INT UNSIGNED NOT NULL DEFAULT 0,
	`fail_count`          INT UNSIGNED NOT NULL DEFAULT 0,
	`status`              ENUM('draft','active','deprecated') NOT NULL DEFAULT 'active',
	PRIMARY KEY (`id`), UNIQUE KEY `uk_recipe` (`name`),
	CONSTRAINT `fk_recipe_bp` FOREIGN KEY (`blueprint_id`) REFERENCES `blueprint` (`id`),
	CONSTRAINT `fk_recipe_src` FOREIGN KEY (`src_lang_version_id`) REFERENCES `language_version` (`id`),
	CONSTRAINT `fk_recipe_dst` FOREIGN KEY (`dst_lang_version_id`) REFERENCES `language_version` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `recipe_step` (
	`id`            INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`recipe_id`     INT UNSIGNED NOT NULL,
	`seq`           INT UNSIGNED NOT NULL,
	`step_kind`     ENUM('collect','bind','emit','verify','repair') NOT NULL,
	`template_id`   INT UNSIGNED NULL,
	`condition`     VARCHAR(255) NULL,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_recipe_step` (`recipe_id`,`seq`),
	CONSTRAINT `fk_rs_recipe` FOREIGN KEY (`recipe_id`) REFERENCES `recipe` (`id`) ON DELETE CASCADE,
	CONSTRAINT `fk_rs_template` FOREIGN KEY (`template_id`) REFERENCES `code_template` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `step_binding` (
	`id`             INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`recipe_step_id` INT UNSIGNED NOT NULL,
	`name`           VARCHAR(128) NOT NULL,
	`value`          TEXT NOT NULL,
	`source`         ENUM('table','column','const','param') NOT NULL DEFAULT 'param',
	PRIMARY KEY (`id`), UNIQUE KEY `uk_step_binding` (`recipe_step_id`,`name`),
	CONSTRAINT `fk_sb_step` FOREIGN KEY (`recipe_step_id`) REFERENCES `recipe_step` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `recipe_stat` (
	`id`           INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`recipe_id`    INT UNSIGNED NOT NULL,
	`success`      INT UNSIGNED NOT NULL DEFAULT 0,
	`fail`         INT UNSIGNED NOT NULL DEFAULT 0,
	`avg_ms`       INT UNSIGNED NULL,
	`last_used_at` DATETIME NULL,
	`confidence`   TINYINT UNSIGNED NOT NULL DEFAULT 80,
	PRIMARY KEY (`id`), UNIQUE KEY `uk_recipe_stat` (`recipe_id`),
	CONSTRAINT `fk_rstat_recipe` FOREIGN KEY (`recipe_id`) REFERENCES `recipe` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

-- ---------------------------------------------------------------------------
-- 6. 生成轨迹 / 学习（5）
-- ---------------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `generation_run` (
	`id`             BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`requirement_id` INT UNSIGNED NULL,
	`recipe_id`      INT UNSIGNED NULL,
	`status`         ENUM('running','accepted','failed','rejected','learned') NOT NULL DEFAULT 'running',
	`attempts`       INT UNSIGNED NOT NULL DEFAULT 0,
	`started_at`     DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	`ended_at`       DATETIME NULL,
	PRIMARY KEY (`id`),
	KEY `idx_run_req` (`requirement_id`),
	CONSTRAINT `fk_run_req` FOREIGN KEY (`requirement_id`) REFERENCES `requirement` (`id`),
	CONSTRAINT `fk_run_recipe` FOREIGN KEY (`recipe_id`) REFERENCES `recipe` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `gen_artifact` (
	`id`      BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`run_id`  BIGINT UNSIGNED NOT NULL,
	`path`    VARCHAR(1024) NOT NULL,
	`sha256`  CHAR(64) NOT NULL,
	`kind`    ENUM('header','source','table','doc','test','other') NOT NULL DEFAULT 'source',
	`accepted` TINYINT(1) NOT NULL DEFAULT 0,
	PRIMARY KEY (`id`),
	KEY `idx_art_run` (`run_id`),
	CONSTRAINT `fk_ga_run` FOREIGN KEY (`run_id`) REFERENCES `generation_run` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `gen_diagnostic` (
	`id`             BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`run_id`         BIGINT UNSIGNED NOT NULL,
	`artifact_id`    BIGINT UNSIGNED NULL,
	`stage`          ENUM('lex','parse','syntax','compile','test','review') NOT NULL,
	`line`           INT UNSIGNED NULL,
	`code`           VARCHAR(64) NULL,
	`message`        TEXT NOT NULL,
	`mapped_step_id` INT UNSIGNED NULL,
	PRIMARY KEY (`id`),
	KEY `idx_diag_run` (`run_id`),
	CONSTRAINT `fk_gd_run` FOREIGN KEY (`run_id`) REFERENCES `generation_run` (`id`) ON DELETE CASCADE,
	CONSTRAINT `fk_gd_step` FOREIGN KEY (`mapped_step_id`) REFERENCES `recipe_step` (`id`)
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `gen_feedback` (
	`id`     INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`run_id` BIGINT UNSIGNED NOT NULL,
	`signal` ENUM('success','fail','human') NOT NULL,
	`score`  TINYINT UNSIGNED NULL,
	`comment` TEXT NULL,
	PRIMARY KEY (`id`),
	CONSTRAINT `fk_gf_run` FOREIGN KEY (`run_id`) REFERENCES `generation_run` (`id`) ON DELETE CASCADE
) ENGINE=InnoDB;

CREATE TABLE IF NOT EXISTS `knowledge_delta` (
	`id`          INT UNSIGNED NOT NULL AUTO_INCREMENT,
	`run_id`      BIGINT UNSIGNED NULL,
	`table_name`  VARCHAR(64) NOT NULL,
	`row_json`    JSON NOT NULL,
	`status`      ENUM('candidate','approved','rejected') NOT NULL DEFAULT 'candidate',
	`created_at`  DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
	PRIMARY KEY (`id`),
	CONSTRAINT `fk_kd_run` FOREIGN KEY (`run_id`) REFERENCES `generation_run` (`id`)
) ENGINE=InnoDB;

INSERT INTO `schema_meta` (`version`) VALUES ('v3.0.0')
ON DUPLICATE KEY UPDATE `version`=VALUES(`version`);

-- ============================================================================
-- 种子：范式 / 模式 / 惯用法 / API / 需求 / 蓝图 / 配方
-- ============================================================================
INSERT INTO `paradigm` (`id`,`name`,`kind`) VALUES
	(1,'object-oriented','oop'),(2,'procedural','procedural'),
	(3,'functional','functional'),(4,'declarative','declarative')
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

INSERT INTO `paradigm_feature` (`paradigm_id`,`name`) VALUES
	(1,'encapsulation'),(1,'inheritance'),(1,'polymorphism'),
	(3,'higher-order-function'),(3,'immutability'),(4,'declarative-rule')
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

INSERT INTO `lang_paradigm` (`language_id`,`paradigm_id`,`support`) VALUES
	(1,2,'full'),(2,1,'full'),(2,2,'full'),(2,3,'partial'),
	(5,1,'full'),(5,3,'partial'),(8,2,'full'),(9,3,'full')
ON DUPLICATE KEY UPDATE `support`=VALUES(`support`);

INSERT INTO `pattern` (`id`,`name`,`category`,`intent`) VALUES
	(1,'factory','creational','create objects without exposing the constructor'),
	(2,'strategy','behavioral','select algorithm at runtime'),
	(3,'observer','behavioral','notify dependents on state change'),
	(4,'error-check','idiom','check every fallible call immediately')
ON DUPLICATE KEY UPDATE `intent`=VALUES(`intent`);

INSERT INTO `pattern_role` (`pattern_id`,`role_name`,`role_kind`,`cardinality`) VALUES
	(1,'creator','type','1'),(1,'product','type','1'),
	(2,'context','type','1'),(2,'strategy','type','1'),
	(3,'subject','type','1'),(3,'observer','type','N')
ON DUPLICATE KEY UPDATE `role_name`=VALUES(`role_name`);

INSERT INTO `pattern_impl` (`pattern_id`,`language_version_id`,`skeleton_template`,`confidence`) VALUES
	(2,2,'class {{name}} { public: virtual int run()=0; };\nclass {{impl}} : public {{name}} { public: int run() override { return 0; } };',80),
	(2,6,'class {{name}}:\n    def run(self):\n        raise NotImplementedError',80)
ON DUPLICATE KEY UPDATE `confidence`=VALUES(`confidence`);

INSERT INTO `idiom` (`id`,`name`,`language_version_id`,`after_form`) VALUES
	(1,'list-comprehension',6,'[f(x) for x in xs]'),
	(2,'error-check',9,'if err != nil { return err }'),
	(3,'raii',2,'std::unique_ptr<T> p(new T());')
ON DUPLICATE KEY UPDATE `after_form`=VALUES(`after_form`);

INSERT INTO `library` (`id`,`name`,`language_version_id`,`kind`,`version`) VALUES
	(1,'iwant',2,'internal','0.1'),(2,'std',2,'std','c++17')
ON DUPLICATE KEY UPDATE `version`=VALUES(`version`);

INSERT INTO `api_symbol` (`id`,`library_id`,`name`,`kind`,`namespace`) VALUES
	(1,1,'Cfile','class','n_file'),(2,1,'Cmy_sql','class','n_my_sql'),
	(3,2,'std::string','class','std'),(4,2,'std::vector','class','std')
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

INSERT INTO `api_signature` (`symbol_id`,`params`,`returns`) VALUES
	(1,JSON_ARRAY(JSON_OBJECT('name','file','type','char*')),'int'),
	(2,JSON_ARRAY(JSON_OBJECT('name','sql','type','char*')),'int'),
	(3,JSON_ARRAY(),'std::string')
ON DUPLICATE KEY UPDATE `returns`=VALUES(`returns`);

INSERT INTO `api_example` (`symbol_id`,`code`,`verified`) VALUES
	(1,'Cfile f; f.f_read("a.txt");',0),
	(2,'Cmy_sql db; db.query("SELECT 1");',0)
ON DUPLICATE KEY UPDATE `code`=VALUES(`code`);

INSERT INTO `api_map` (`src_symbol_id`,`dst_symbol_id`,`mapping_kind`,`confidence`) VALUES
	(4,4,'equivalent',60)
ON DUPLICATE KEY UPDATE `confidence`=VALUES(`confidence`);

INSERT INTO `requirement` (`id`,`title`,`text`,`language_version_id`,`priority`) VALUES
	(1,'add sha1 command to file package','Add a sha1 command to Cfile: sha1 <FileName>, prints hex digest, exit 0/1.',2,80)
ON DUPLICATE KEY UPDATE `title`=VALUES(`title`);

INSERT INTO `requirement_item` (`requirement_id`,`seq`,`kind`,`text`) VALUES
	(1,1,'function','worker computes sha1 of file'),(1,2,'interface','action word sha1 + HELP'),(1,3,'quality','no new warnings')
ON DUPLICATE KEY UPDATE `text`=VALUES(`text`);

INSERT INTO `acceptance_criterion` (`item_id`,`kind`,`expr`,`expected`) VALUES
	(1,'compile','zig c++ -c worker.cpp','exit=0'),(2,'static','action table row exists','sha1'),(3,'compile','-Wall -Wextra','0 warning')
ON DUPLICATE KEY UPDATE `expr`=VALUES(`expr`);

INSERT INTO `spec_constraint` (`requirement_id`,`name`,`kind`,`expr`) VALUES
	(1,'no-system','security','must not call system()')
ON DUPLICATE KEY UPDATE `expr`=VALUES(`expr`);

INSERT INTO `blueprint` (`id`,`name`,`kind`,`language_version_id`) VALUES
	(1,'iwant-add-command','cli_command',2),(2,'iwant-add-worker','worker',2)
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

INSERT INTO `blueprint_module` (`blueprint_id`,`seq`,`module_name`,`artifact_kind`) VALUES
	(1,1,'worker_header','header'),(1,2,'worker_source','source'),
	(1,3,'action_table','table'),(1,4,'dispatch','registration')
ON DUPLICATE KEY UPDATE `module_name`=VALUES(`module_name`);

INSERT INTO `recipe` (`id`,`name`,`blueprint_id`,`src_lang_version_id`,`dst_lang_version_id`) VALUES
	(1,'iwant-add-command-g1',1,2,2),(2,'python-function-g1',2,6,6)
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`);

INSERT INTO `recipe_step` (`recipe_id`,`seq`,`step_kind`,`condition`) VALUES
	(1,1,'collect','language=file'),(1,2,'bind','action=next'),(1,3,'emit','template=iwant-add-command'),
	(1,4,'verify','compile'),(2,1,'emit','template=python-function')
ON DUPLICATE KEY UPDATE `condition`=VALUES(`condition`);

INSERT INTO `step_binding` (`recipe_step_id`,`name`,`value`,`source`) VALUES
	(1,'package','file','param'),(2,'action_value','73','table'),(3,'template','iwant-add-command','const'),(4,'compiler','zig','param')
ON DUPLICATE KEY UPDATE `value`=VALUES(`value`);

INSERT INTO `recipe_stat` (`recipe_id`,`success`,`fail`,`confidence`) VALUES
	(1,2,0,90),(2,0,0,60)
ON DUPLICATE KEY UPDATE `success`=VALUES(`success`);
