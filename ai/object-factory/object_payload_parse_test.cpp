// ai/object-factory/object_payload_parse_test.cpp
// Runtime test: payload -> PayloadState (the pure half of the loader).
#include "object/object_payload.h"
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
	n_object_payload::PayloadState st;
	std::string s = n_object_payload::object_payload(1.5, -2, 3, 10, 20, 30, 5ULL);

	check(n_object_payload::payload_parse(s, st), "parse ok");
	check(st.x == 1.5 && st.y == -2 && st.z == 3, "coord round-trip");
	check(st.start == 10 && st.at == 20 && st.end == 30, "time round-trip");
	check(st.has_action && st.action == 5, "action round-trip");

	n_object_payload::PayloadState st2;
	check(n_object_payload::payload_parse("{\"time\":{\"start\":1}}", st2), "partial payload ok");
	check(st2.x == 0 && st2.y == 0 && st2.z == 0, "missing coord defaults to 0");
	check(st2.start == 1 && st2.at == 0, "partial time");

	n_object_payload::PayloadState st3;
	check(!n_object_payload::payload_parse("{", st3), "malformed rejected");
	check(!n_object_payload::payload_parse("1", st3), "non-object rejected");
	check(!n_object_payload::payload_parse("", st3), "empty rejected");

	printf("checks=10 fail=%d\n", g_fail);
	return (g_fail == 0) ? 0 : 1;
}
