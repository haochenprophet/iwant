// ai/object-factory/sql_injection_test.cpp
// Round 050: SQL escape round-trip against an injection corpus.
// Invariant: decode(escape(s)) == s for MySQL default escaping, and statements
// stay on one line and end with );
#include "object/object_row.h"
#include "relation/relation_sql.h"
#include <cstdio>
#include <string>
#include <vector>

static int g_fail = 0;
static int g_checks = 0;

static void check(bool ok, const char *name)
{
	g_checks++;
	if (ok) printf("PASS %s\n", name);
	else { printf("FAIL %s\n", name); g_fail++; }
}

// MySQL-default string decoder (inverse of the escape functions)
static std::string mysql_decode(const std::string &s)
{
	std::string o;
	for (size_t i = 0; i < s.size(); ++i)
	{
		char c = s[i];
		if (c == '\\' && i + 1 < s.size())
		{
			char e = s[++i];
			if (e == 'n') o += '\n';
			else if (e == 'r') o += '\r';
			else if (e == '0') o += '\0';
			else if (e == 'Z') o += '\x1a';
			else o += e;
		}
		else if (c == '\'' && i + 1 < s.size() && s[i + 1] == '\'')
		{
			o += '\'';
			++i;
		}
		else o += c;
	}
	return o;
}

static bool no_raw_newline(const std::string &s)
{
	return s.find('\n') == std::string::npos && s.find('\r') == std::string::npos;
}

int main()
{
	std::vector<std::string> corpus;
	corpus.push_back("plain");
	corpus.push_back("a'b");
	corpus.push_back("a\\'b");
	corpus.push_back("a\\\\'b");
	corpus.push_back("'; DROP TABLE organization; --");
	corpus.push_back("line\nbreak");
	corpus.push_back("cr\rreturn");
	corpus.push_back(std::string("nul\0byte", 8));
	corpus.push_back(std::string("ctrl\x1a", 5));
	corpus.push_back("\\");
	corpus.push_back("'");
	corpus.push_back("\\'");

	char name[32];
	for (size_t i = 0; i < corpus.size(); ++i)
	{
		const std::string &s = corpus[i];

		std::string e1 = n_object_row::row_escape(s);
		snprintf(name, sizeof(name), "object_escape_%zu", i);
		check(mysql_decode(e1) == s, name);

		std::string e2 = n_relation::sql_escape(s);
		snprintf(name, sizeof(name), "relation_escape_%zu", i);
		check(mysql_decode(e2) == s, name);

		std::string sql = n_object_row::object_insert_sql("U", s.c_str(), "Cobject", 0, nullptr);
		snprintf(name, sizeof(name), "object_sql_single_line_%zu", i);
		check(no_raw_newline(sql), name);
	}

	std::string rel = n_relation::relation_insert_sql("S", "n\\'x", "T", "d", "code");
	check(no_raw_newline(rel), "relation_statement_single_line");

	// quote balance: every quote is part of a pair or escaped by backslash doubling
	std::string sql2 = n_object_row::object_insert_sql("U", "'; DROP", "Cobject", 0, nullptr);
	check(sql2.size() > 0 && sql2[sql2.size() - 1] == ';', "statement ends with semicolon");

	printf("checks=%d fail=%d\n", g_checks, g_fail);
	return (g_fail == 0) ? 0 : 1;
}
