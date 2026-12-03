// ai/object-factory/e2e_roundtrip_test.cpp
// Integration test over the pure serialization pipeline:
//   payload build -> payload parse -> rebuild fields -> payload build again
//   relation rows -> filter -> resolve -> missing count
//   family rows -> order rebuild
// No Object linking, no database: this is the data-contract layer of G18.
#include "object/object_payload.h"
#include "object/object_family.h"
#include "relation/relation_row.h"
#include <cstdio>
#include <string>
#include <list>
#include <map>

static int g_fail = 0;
static void check(bool ok, const char *name)
{
	if (ok) printf("PASS %s\n", name);
	else { printf("FAIL %s\n", name); g_fail++; }
}

int main()
{
	using namespace n_object_payload;
	using namespace n_relation;
	using namespace n_object_family;

	// ---- 1. object state round-trip (payload -> state -> payload)
	std::string p1 = object_payload(1.5, -2, 3, 10, 20, 30, 5);
	PayloadState st;
	check(payload_parse(p1, st), "payload parse");
	check(st.x == 1.5 && st.y == -2 && st.z == 3, "coord preserved");
	check(st.start == 10 && st.at == 20 && st.end == 30, "time preserved");

	std::string p2 = object_payload(st.x, st.y, st.z, st.start, st.at, st.end, st.action);
	check(p1 == p2, "payload write->read->write stable");

	// ---- 2. relation rows: filter + resolve + missing
	std::list<RelationRow> rows;
	rows.push_back(RelationRow("A", "code", "B"));
	rows.push_back(RelationRow("A", "human", "C"));
	rows.push_back(RelationRow("A", "code", "MISSING"));
	rows.push_back(RelationRow("A", "bogus", "C"));
	rows.push_back(RelationRow("B", "code", "A"));

	std::list<RelationRow> mine;
	check(filter_relation_rows(rows, "A", mine) == 4, "A owns 4 rows");
	check(mine.size() == 4, "A row count");

	std::map<std::string, int> known;
	known["A"] = 1; known["B"] = 1; known["C"] = 1;
	int attached = 0, missing = 0;
	for (std::list<RelationRow>::iterator it = mine.begin(); it != mine.end(); ++it)
	{
		if (known.count(it->value_uuid) == 0) { missing++; continue; }
		if (relation_type_from_name(it->type.c_str()) == RelationType::none) { missing++; continue; }
		attached++;
	}
	check(attached == 2, "attached = B(code) + C(human)");
	check(missing == 2, "missing = MISSING + bogus type");

	// ---- 3. family order rebuild
	std::list<FamilyRow> fam;
	fam.push_back(FamilyRow("C1", "C2"));
	fam.push_back(FamilyRow("C2", "C3"));
	fam.push_back(FamilyRow("C3", ""));
	std::list<std::string> order;
	check(order_children("C1", fam, order) == 3, "family order count");
	check(order.front() == "C1" && order.back() == "C3", "family order shape");

	// ---- 4. export again and compare (write->read->write of the graph edges)
	std::list<RelationRow> exported;
	for (std::list<RelationRow>::iterator it = mine.begin(); it != mine.end(); ++it)
	{
		if (known.count(it->value_uuid) == 0) continue;
		if (relation_type_from_name(it->type.c_str()) == RelationType::none) continue;
		exported.push_back(*it);
	}
	check(exported.size() == 2, "exported rows = attached rows");
	check(exported.front().value_uuid == "B" && exported.back().value_uuid == "C", "export order preserved");

	printf("checks=12 fail=%d\n", g_fail);
	return (g_fail == 0) ? 0 : 1;
}
