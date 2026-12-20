#ifndef MY_SQL_ACTION_H
#define MY_SQL_ACTION_H

#include "action/action_type.h"

enum class MySqlActionClass
{
	none,
	select,
	delete_,
	create,
	insert,
	alert,
	update,
	drop,
	query,
};

enum class MySqlAtcion {
	none,
	create_db,
	create_tab,
	drop_db,
	drop_tab,
	query,
	verify_id,
	add_uuid,
	update_uuid,
	show_db,
	show_tab,
	show_col,
	is_exist,
};
//alert
#define ADD_UUID_COLUMN "ALTER TABLE `%s`.`%s` ADD COLUMN `uuid` VARCHAR(45) NOT NULL;"
//create
#define CREATE_DB "CREATE SCHEMA `%s` DEFAULT CHARACTER SET utf8 ;"
//drop
#define DROP_DB "DROP DATABASE `%s` ;"
#define DROP_TAB "DROP TABLE `%s`.`%s`;"
//select
#define SELECT_ID_X "SELECT %s FROM `%s`.`%s` ;"
#define UPDATE_ID_X "UPDATE `%s`.`%s` SET `%s`='%lld' WHERE `%s`='%lld';"
#define ALTER_AUTO_INCREMENT "ALTER TABLE `%s`.`%s` AUTO_INCREMENT =%lld;"
#define SELECT_UUID "SELECT %s FROM `%s`.`%s` ;"
#define UPDATE_UUID "UPDATE `%s`.`%s` SET `uuid` = '%s' WHERE(`%s` = '%s');"
#define IS_EXIST "SELECT %s FROM `%s`.`%s`  WHERE %s = \"%s\"  LIMIT 1;"
//show
#define SHOW_DB "SHOW DATABASES ;"
#define SHOW_TAB "SHOW TABLES FROM %s ;" //db
#define SHOW_COL "SHOW COLUMNS FROM %s.%s ;" //db.tab
//other or long define
#define CREATE_TAB "\
			CREATE TABLE `%s`.`%s` (\
			`id` BIGINT NOT NULL AUTO_INCREMENT, \
			`uuid` VARCHAR(45) NOT NULL, \
			`time` DATETIME NOT NULL DEFAULT NOW(), \
			`type` INT NULL, \
			`object` VARCHAR(1000) NULL COMMENT 'object is everything:url link name script code node...', \
			`value` VARCHAR(1000) NULL COMMENT 'key=obj value', \
			`digital` DOUBLE NULL, \
			`text` TEXT NULL, \
			`memory` LONGBLOB NULL, \
			`priority` INT NULL, \
			`status` VARCHAR(45) NULL, \
			`remark` VARCHAR(1000) NULL, \
			`node` VARCHAR(45) NULL COMMENT 'node name organization tree ', \
			`parents` VARCHAR(45) NULL, \
			`firstchild` VARCHAR(45) NULL, \
			`nextsibling` VARCHAR(45) NULL, \
			`depend` VARCHAR(45) NULL, \
			`feedback` VARCHAR(45) NULL COMMENT 'result feedback', \
			`ext_url` VARCHAR(200) NULL COMMENT 'External relationship db', \
			`ext_db` VARCHAR(200) NULL COMMENT 'External relationship db_name', \
			`ext_tab` VARCHAR(100) NULL COMMENT 'External relationship table name.', \
			`ext_uuid` VARCHAR(45) NULL COMMENT 'External relationship uuid', \
			`author` VARCHAR(45) NULL COMMENT 'name or user db uuid', \
			`method` VARCHAR(45) NULL COMMENT 'uuid', \
			`action` VARCHAR(45) NULL COMMENT 'action uuid ', \
			`task` VARCHAR(45) NULL, \
			`plan` VARCHAR(45) NULL, \
			`event` VARCHAR(45) NULL COMMENT 'event uuid', \
			`property` VARCHAR(45) NULL COMMENT 'property uuid', \
			`family` VARCHAR(45) NULL COMMENT 'family uuid', \
			`command` VARCHAR(45) NULL COMMENT 'command uuid ', \
			`require` VARCHAR(45) NULL COMMENT 'require uuid', \
			`result` VARCHAR(45) NULL COMMENT 'result uuid', \
			`input` VARCHAR(45) NULL COMMENT 'Input uuid ', \
			`output` VARCHAR(45) NULL COMMENT 'output uuid ', \
			`head` VARCHAR(45) NULL COMMENT 'head uuid', \
			`body` VARCHAR(45) NULL COMMENT 'body uuid', \
			`tail` VARCHAR(45) NULL COMMENT 'tail uuid', \
			`timeline` VARCHAR(45) NULL COMMENT 'timeline uuid ', \
			`location` VARCHAR(45) NULL COMMENT 'location uuid ', \
			`solution` VARCHAR(45) NULL COMMENT 'how to do', \
			PRIMARY KEY(`id`, `uuid`), \
				UNIQUE INDEX `id_UNIQUE` (`id` ASC) VISIBLE, \
				UNIQUE INDEX `uuid_UNIQUE` (`uuid` ASC) VISIBLE) \
				ENGINE = InnoDB \
				DEFAULT CHARACTER SET = utf8 \
				COMMENT = 'object+ unique data';"

//CLI help text: defined here so my_sql_action.i and other TUs share one copy.
#define CMYSQL_MAIN_HELP "Cmy_sql request cmd line input: [1]action [2]password [3]use_db_name |sql [4]tab_name | db_name [5]tab_field [6]col_value"
#define ADD_UUID_HELP  "cmd:Cmy_sql add_uuid password use_db  tab_name"
#define UPDATE_UUID_HELP "cmd:Cmy_sql update_uuid password use_db  tab_name  id_field "
#define VERIFY_ID_HELP "cmd:Cmy_sql verify_id password use_db  tab_name  id_field"
#define CREATE_TAB_HELP "cmd:Cmy_sql create_tab password use_db  tab_name "
#define CREATE_DB_HELP "cmd:Cmy_sql create_db password db_name "
#define DROP_DB_HELP "cmd:Cmy_sql drop_db password db_name "
#define DROP_TAB_HELP "cmd:Cmy_sql drop_tab password db_name  tab_name "
#define QUERY_HELP "cmd:Cmy_sql query password sql_string "
#define SHOW_DB_HELP "cmd:Cmy_sql show_db password "
#define SHOW_TAB_HELP "cmd:Cmy_sql show_tab password use_db "
#define SHOW_COL_HELP "cmd:Cmy_sql show_col password use_db tab_name "
#define IS_EXIST_HELP "cmd:Cmy_sql is_exist password use_db tab_name col_name col_value"

#endif
