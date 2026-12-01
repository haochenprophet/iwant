#ifndef OBJECT_ROW_H
#define OBJECT_ROW_H

#include <string>
#include <stdio.h>

/*
 Round 009: object -> organization row (v2 with class_name/action/payload).
 Pure functions: no Object dependency, so they can be compiled and RUN
 without linking the framework or a database.
*/

namespace n_object_row {

	inline std::string row_escape(const std::string &s)
	{
		std::string o;
		for (size_t i = 0; i < s.size(); ++i)
		{
			//Round 049: MySQL treats backslash as an escape character by default;
			//escape it (and control chars) so values cannot break out of the quote.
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

	inline std::string null_or_quote(const char *s)
	{
		if (s == nullptr) return "NULL";
		std::string q = "'";
		q += row_escape(s);
		q += "'";
		return q;
	}

	inline std::string object_insert_sql(const char *uuid, const char *name, const char *class_name,
		unsigned long long action, const char *payload_json)
	{
		char act[32];
		snprintf(act, sizeof(act), "%llu", action);

		std::string sql = "INSERT INTO organization (uuid,name,type,class_name,action,payload,status) VALUES (";
		sql += null_or_quote(uuid);
		sql += ",";
		sql += null_or_quote(name);
		sql += ",'node',";
		sql += null_or_quote(class_name);
		sql += ",";
		sql += act;
		sql += ",";
		sql += null_or_quote(payload_json);
		sql += ",'normal');";
		return sql;
	}

}//namespace n_object_row

#endif
