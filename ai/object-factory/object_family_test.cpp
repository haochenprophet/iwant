// ai/object-factory/object_family_test.cpp
// Runtime test: rebuild child order from sibling links (pure).
#include "object/object_family.h"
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
	using namespace n_object_family;

	std::list<FamilyRow> rows;
	rows.push_back(FamilyRow("C1", "C2"));
	rows.push_back(FamilyRow("C2", "C3"));
	rows.push_back(FamilyRow("C3", ""));
	rows.push_back(FamilyRow("X1", "X2"));

	std::list<std::string> out;
	check(order_children("C1", rows, out) == 3, "chain count");
	check(out.front() == "C1" && out.back() == "C3", "chain order");

	std::list<std::string> broken;
	check(order_children("C1", std::list<FamilyRow>(), broken) == 1, "broken link stops after first");

	std::list<FamilyRow> cyc;
	cyc.push_back(FamilyRow("A", "B"));
	cyc.push_back(FamilyRow("B", "A"));
	std::list<std::string> co;
	check(order_children("A", cyc, co) == 2, "cycle stopped");

	std::list<std::string> empty;
	check(order_children("", rows, empty) == 0, "empty first");
	check(order_children(nullptr, rows, empty) == 0, "null first");

	printf("checks=6 fail=%d\n", g_fail);
	return (g_fail == 0) ? 0 : 1;
}
