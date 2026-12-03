// ai/object-factory/relation_sql_test.cpp
// Runtime test for the pure relation->SQL functions (no Object dependency).
#include "relation/relation_sql.h"
#include <cstdio>
#include <string>

static int g_fail = 0;

static void check(bool ok, const char *name)
{
	if (ok) printf("PASS %s\n", name);
	else { printf("FAIL %s\n", name); g_fail++; }
}

int main()
{
	check(n_relation::sql_escape("O'Reilly") == "O''Reilly", "escape single quote");
	check(n_relation::sql_escape("abc") == "abc", "escape plain");

	std::string sql = n_relation::relation_insert_sql("U1", "Ccar", "U2", "Cwheel", "code");
	check(sql.find("VALUES ('U1','Ccar','relation','U2','code','Cwheel')") != std::string::npos, "insert row shape");
	check(sql.find("INSERT INTO organization") == 0, "insert prefix");

	std::string bad = n_relation::relation_insert_sql("U'1", "a'b", nullptr, nullptr, "time");
	check(bad.find("U''1") != std::string::npos, "escape uuid");
	check(bad.find("a''b") != std::string::npos, "escape name");
	check(bad.find("''") != std::string::npos, "null fields become empty");

	printf("checks=%d fail=%d\n", 7, g_fail);
	return (g_fail == 0) ? 0 : 1;
}
