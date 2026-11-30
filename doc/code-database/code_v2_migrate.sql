-- ============================================================================
-- code_v2_migrate.sql — 旧 `code` 库（7 表）迁移到 v2 schema
-- 前置：先执行 code_v2.sql（建新表 + 种子）
-- 特性：可重复执行（幂等）；旧表只改名不删；旧数据尽量搬迁；建兼容视图
-- ============================================================================
USE `code`;
SET NAMES utf8mb4;

DROP PROCEDURE IF EXISTS `code_rename_legacy`;
DELIMITER $$
CREATE PROCEDURE `code_rename_legacy`()
BEGIN
	IF EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='class')
	   AND NOT EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='legacy_class') THEN
		RENAME TABLE `class` TO `legacy_class`;
	END IF;
	IF EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='lang')
	   AND NOT EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='legacy_lang') THEN
		RENAME TABLE `lang` TO `legacy_lang`;
	END IF;
	IF EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='string')
	   AND NOT EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='legacy_string') THEN
		RENAME TABLE `string` TO `legacy_string`;
	END IF;
	IF EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='temp')
	   AND NOT EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='legacy_temp') THEN
		RENAME TABLE `temp` TO `legacy_temp`;
	END IF;
	IF EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='token')
	   AND NOT EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='legacy_token') THEN
		RENAME TABLE `token` TO `legacy_token`;
	END IF;
	IF EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='token_type')
	   AND NOT EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='legacy_token_type') THEN
		RENAME TABLE `token_type` TO `legacy_token_type`;
	END IF;
	IF EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='type')
	   AND NOT EXISTS (SELECT 1 FROM information_schema.tables WHERE table_schema='code' AND table_name='legacy_type') THEN
		RENAME TABLE `type` TO `legacy_type`;
	END IF;
END$$
DELIMITER ;

CALL `code_rename_legacy`();
DROP PROCEDURE IF EXISTS `code_rename_legacy`;

-- 1) 旧 type → language（24 行语言/文件类型）
INSERT IGNORE INTO `language` (`code`,`name`,`family`,`status`)
SELECT LOWER(REPLACE(`name`,' ','_')), `name`, 'legacy', 'active' FROM `legacy_type`;

-- 2) 旧 type.suffix → file_ext（挂到该语言第一个版本；没有版本则跳过）
INSERT IGNORE INTO `file_ext` (`language_version_id`,`ext`,`kind`)
SELECT lv.`id`, t.`suffix`, 'source'
FROM `legacy_type` t
JOIN `language` l ON l.`name`=t.`name`
JOIN `language_version` lv ON lv.`language_id`=l.`id`
WHERE t.`suffix` IS NOT NULL AND t.`suffix`<>'';

-- 3) 旧 token_type → 新 token_type（补 5 类，已存在则跳过）
INSERT IGNORE INTO `token_type` (`name`) SELECT `name` FROM `legacy_token_type`;

-- 4) 旧 string → 新 string（保留 i18n 文案）
INSERT IGNORE INTO `string` (`name`,`value`,`lang`,`when`,`who`,`where`,`remark`)
SELECT `name`, `value`, IFNULL(`lang`,'en'), IFNULL(`when`,NOW()), `who`, `where`, `remark`
FROM `legacy_string`;

-- 5) 兼容视图（旧查询可继续跑）
CREATE OR REPLACE VIEW `v_legacy_type`      AS SELECT * FROM `legacy_type`;
CREATE OR REPLACE VIEW `v_legacy_class`     AS SELECT * FROM `legacy_class`;
CREATE OR REPLACE VIEW `v_legacy_token`     AS SELECT * FROM `legacy_token`;
CREATE OR REPLACE VIEW `v_legacy_temp`      AS SELECT * FROM `legacy_temp`;
CREATE OR REPLACE VIEW `v_legacy_lang`      AS SELECT * FROM `legacy_lang`;
CREATE OR REPLACE VIEW `v_legacy_string`    AS SELECT * FROM `legacy_string`;

-- 6) 校验：迁移后应有 24 个 language，16 个内置语言在种子里已有
SELECT COUNT(*) AS legacy_type_rows FROM `legacy_type`;
SELECT COUNT(*) AS language_rows FROM `language`;
SELECT COUNT(*) AS file_ext_rows FROM `file_ext`;
SELECT COUNT(*) AS token_type_rows FROM `token_type`;
