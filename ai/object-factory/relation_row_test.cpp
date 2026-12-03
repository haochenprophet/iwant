// ai/object-factory/relation_row_test.cpp
// Runtime test: relation row filtering (pure).
#include "relation/relation_row.h"
#include <cstdio>
#include <string>
#include <list>

static int g_fail = 0;
static void check(bool ok, const char *name)
{
	if (ok) printf("PASS %s\n", name);
	else { printf("FAIL %s\n", name); g_fail++; }
}

int main()
{
	using namespace n_relation;

	std::list<RelationRow> rows;
	rows.push_back(RelationRow("U1", "code", "U2"));
	rows.push_back(RelationRow("U2", "human", "U3"));
	rows.push_back(RelationRow("U1", "time", "U4"));
	rows.push_back(RelationRow("U1", "logic", ""));

	std::list<RelationRow> out;
	check(filter_relation_rows(rows, "U1", out) == 2, "filter count (empty target skipped)");
	check(out.size() == 2, "filter size");
	check(out.front().type == "code" && out.front().value_uuid == "U2", "order preserved");

	std::list<RelationRow> none;
	check(filter_relation_rows(rows, "U9", none) == 0, "no match");
	check(filter_relation_rows(rows, nullptr, none) == 0, "null source");

	check(relation_type_from_name("time") == RelationType::time, "type time");
	check(relation_type_from_name("positional") == RelationType::positional, "type positional");
	check(relation_type_from_name("bogus") == RelationType::none, "type unknown");
	check(relation_type_from_name(nullptr) == RelationType::none, "type null");

	printf("checks=9 fail=%d\n", g_fail);
	return (g_fail == 0) ? 0 : 1;
}
