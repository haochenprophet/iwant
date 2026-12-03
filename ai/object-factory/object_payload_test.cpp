// ai/object-factory/object_payload_test.cpp
// Runtime test for object_payload (pure) + round-trip through the JSON parser.
#include "object/object_payload.h"
#include <cstdio>
#include <string>

static int g_fail = 0;
static void check(bool ok, const char *name)
{
	if (ok) printf("PASS %s\n", name);
	else { printf("FAIL %s\n", name); g_fail++; }
}

static const n_object_json::JsonValue *member(const n_object_json::JsonValue &o, const char *key)
{
	for (size_t i = 0; i < o.obj.size(); ++i)
		if (o.obj[i].first == key) return &o.obj[i].second;
	return nullptr;
}

int main()
{
	using namespace n_object_json;

	std::string s = n_object_payload::object_payload(1, 2, 3, 10, 20, 30, 5ULL);
	check(s == "{\"coord\":{\"x\":1,\"y\":2,\"z\":3},\"time\":{\"start\":10,\"at\":20,\"end\":30},\"action\":5}", "exact payload");

	JsonValue v;
	check(json_parse(s, v), "parse payload");
	check(v.type == JsonType::object_, "root is object");

	const JsonValue *coord = member(v, "coord");
	check(coord != nullptr && coord->type == JsonType::object_, "coord object");
	const JsonValue *x = coord ? member(*coord, "x") : nullptr;
	check(x != nullptr && x->type == JsonType::number_ && x->num == 1.0, "coord.x == 1");

	const JsonValue *tm = member(v, "time");
	const JsonValue *at = tm ? member(*tm, "at") : nullptr;
	check(at != nullptr && at->num == 20.0, "time.at == 20");

	const JsonValue *act = member(v, "action");
	check(act != nullptr && act->num == 5.0, "action == 5");

	// round-trip stability
	JsonValue v2;
	check(json_parse(json_dump(v), v2) && json_dump(v2) == json_dump(v), "dump(parse(dump(v))) stable");

	// fractional / negative
	std::string f = n_object_payload::object_payload(-1.5, 0.25, 0, -1, 0, 1, 18446744073709551615ULL);
	check(f.find("\"x\":-1.5") != std::string::npos, "negative double");
	check(f.find("\"action\":18446744073709551615") != std::string::npos, "max uint64 action");

	printf("checks=10 fail=%d\n", g_fail);
	return (g_fail == 0) ? 0 : 1;
}
