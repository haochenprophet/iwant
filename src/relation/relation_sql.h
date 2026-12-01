#ifndef RELATION_SQL_H
#define RELATION_SQL_H

#include <string>

/*
 Round 008: relation -> organization row.
 Pure functions (no Object dependency) so they can be compiled and RUN in a
 standalone test without linking the whole object world.

 Row mapping (one row per relation):
   uuid         = source object uuid
   name         = source object name
   value_type   = 'relation'
   value_uuid   = target object uuid
   relationship = relation type name (time/human/logic/mathematics/code/positional)
   remark       = target object name
*/

namespace n_relation {

	inline std::string sql_escape(const std::string &s)
	{
		std::string o;
		for (size_t i = 0; i < s.size(); ++i)
		{
			//Round 049: same escaping rule as object_row (backslash is an escape in MySQL)
			if (s[i] == '\\') o += "\\\\";
			else if (s[i] == '\'') o += "''";
			else if (s[i] == '\n') o += "\\n";
			else if (s[i] == '\r') o += "\\r";
			else if (s[i] == '\0') o += "\\0";
			else if (s[i] == '\x1a') o += "\\Z";
			else o += s[i];
		}
		return o;
	}

	inline std::string relation_insert_sql(const char *src_uuid, const char *src_name,
		const char *dst_uuid, const char *dst_name, const char *type)
	{
		std::string sql = "INSERT INTO organization (uuid,name,value_type,value_uuid,relationship,remark) VALUES ('";
		sql += sql_escape(src_uuid != nullptr ? src_uuid : "");
		sql += "','";
		sql += sql_escape(src_name != nullptr ? src_name : "");
		sql += "','relation','";
		sql += sql_escape(dst_uuid != nullptr ? dst_uuid : "");
		sql += "','";
		sql += sql_escape(type != nullptr ? type : "");
		sql += "','";
		sql += sql_escape(dst_name != nullptr ? dst_name : "");
		sql += "');";
		return sql;
	}

}//namespace n_relation

#endif
