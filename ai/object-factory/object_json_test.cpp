// ai/object-factory/object_json_test.cpp
// Runtime test for the minimal JSON writer + parser (write -> parse -> write).
#include "object/object_json.h"
#include <cstdio>
#include <string>
#include <list>

static int g_fail = 0;
static void check(bool ok, const char *name)
{
	if (ok) printf("PASS %s\n", name);
	else { printf("FAIL %s\n", name); g_fail++; }
}

static bool roundtrip(const std::string &in, const std::string &expect)
{
	n_object_json::JsonValue v;
	if (!n_object_json::json_parse(in, v)) return false;
	return n_object_json::json_dump(v) == expect;
}

int main()
{
	using namespace n_object_json;

	// ---- writer (Round 010)
	check(json_quote("abc") == "\"abc\"", "plain quote");
	check(json_quote("a\"b") == "\"a\\\"b\"", "escape quote");
	check(json_quote("a\\b") == "\"a\\\\b\"", "escape backslash");
	check(json_quote("a\nb") == "\"a\\nb\"", "escape newline");
	check(json_quote(std::string("a\x01") + "b") == "\"a\\u0001b\"", "control char");
	check(json_number(-42) == "-42", "number negative");
	check(json_double(1.5) == "1.5", "double");
	std::list<std::string> kvs;
	kvs.push_back(json_kv("action", json_number(5)));
	check(json_object(kvs) == "{\"action\":5}", "object assembly");

	// ---- parser + round-trip (Round 011)
	check(roundtrip("123", "123"), "rt integer");
	check(roundtrip("1.5", "1.5"), "rt double");
	check(roundtrip("true", "true"), "rt true");
	check(roundtrip("false", "false"), "rt false");
	check(roundtrip("null", "null"), "rt null");
	check(roundtrip("\"a\\nb\"", "\"a\\nb\""), "rt escaped string");
	check(roundtrip("{}", "{}"), "rt empty object");
	check(roundtrip("[]", "[]"), "rt empty array");
	check(roundtrip("{\"a\":1,\"b\":[true,null]}", "{\"a\":1,\"b\":[true,null]}"), "rt object with array");
	check(roundtrip("{\"x\":{\"y\":2}}", "{\"x\":{\"y\":2}}"), "rt nested object");
	check(roundtrip("\"\\u0041\"", "\"A\""), "rt unicode escape");
	check(roundtrip("\"\\uD83D\\uDE00\"", "\"\xF0\x9F\x98\x80\""), "rt surrogate pair to utf8");
	check(roundtrip(" 1 ", "1"), "rt whitespace");

	// ---- parser errors
	JsonValue bad;
	check(!json_parse("", bad), "error empty");
	check(!json_parse("{", bad), "error truncated object");
	check(!json_parse("[1,]", bad), "error trailing comma");
	check(!json_parse("1 2", bad), "error trailing garbage");
	check(!json_parse("\"abc", bad), "error unterminated string");

	printf("checks=23 fail=%d\n", g_fail);
	return (g_fail == 0) ? 0 : 1;
}
