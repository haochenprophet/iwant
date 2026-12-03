// ai/object-factory/object_row_test.cpp
// Runtime test for object -> organization v2 row (pure functions).
#include "object/object_row.h"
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
	std::string a = n_object_row::object_insert_sql("U1", "Ccar", "Ccar", 5ULL, nullptr);
	check(a.find("VALUES ('U1','Ccar','node','Ccar',5,NULL,'normal')") != std::string::npos, "row shape with NULL payload");
	check(a.find("INSERT INTO organization") == 0, "insert prefix");

	std::string b = n_object_row::object_insert_sql("U'2", "a'b", "C'a", 0ULL, "{\"x\":1}");
	check(b.find("U''2") != std::string::npos, "escape uuid");
	check(b.find("a''b") != std::string::npos, "escape name");
	check(b.find("C''a") != std::string::npos, "escape class");
	check(b.find(",0,") != std::string::npos, "action zero");
	check(b.find("'{\"x\":1}'") != std::string::npos, "payload quoted");

	std::string c = n_object_row::object_insert_sql(nullptr, nullptr, nullptr, 18446744073709551615ULL, nullptr);
	check(c.find("VALUES (NULL,NULL,'node',NULL,18446744073709551615,NULL,'normal')") != std::string::npos, "nulls and max action");

	printf("checks=8 fail=%d\n", g_fail);
	return (g_fail == 0) ? 0 : 1;
}
