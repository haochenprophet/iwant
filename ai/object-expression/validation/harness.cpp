#include "object/object.h"
#include "libc/libc.h"

#include <cmath>
#include <cstring>
#include <iostream>

static int checks = 0;
static int fails = 0;

static void check(const char *name, bool ok)
{
	++checks;
	if (ok) std::cout << "PASS  " << name << "\n";
	else { ++fails; std::cout << "FAIL  " << name << "\n"; }
}

class CEcho : public Object
{
public:
	CEcho()
	{
		this->name = "CEcho";
		this->alias = "echo";
	}
	bool can_call_expression(const std::string &alias,
		const std::vector<Cexpr_value> &args) const override
	{
		return alias == "echo" && args.size() == 1;
	}
	int invoke_call_expression(const std::string &alias,
		const std::vector<Cexpr_value> &args, Cexpr_result &result) override
	{
		if (alias != "echo" || args.size() != 1) return -1;
		result.value = args[0];
		result.status = 0;
		return 0;
	}
};

int main()
{
	Object root;
	Clibc libc;
	root.addMe(&libc);

	Cexpr_result r;
	Cexpr_node parsed;
	check("parse strict alias", root.parse_call_expression("strlen(\"hello\")", parsed) == 0 &&
		parsed.alias == "strlen" && parsed.args.size() == 1);

	check("strlen literal", root.eval_call_expression("strlen(\"hello\")", r) == 0 &&
		r.status == 0 && r.value.type == cexpr_uint && r.value.u == 5 && r.value.i == 5);

	check("nested call", root.eval_call_expression("printf(\"%d\", abs(-7))", r) == 0 &&
		r.status == 0 && r.output == "7");

	check("string comment markers", root.eval_call_expression("strlen(\"a//b\")", r) == 0 &&
		r.value.i == 4);

	check("comments around args", root.eval_call_expression("strlen(/*x*/ \"abc\" // tail\n)", r) == 0 &&
		r.value.i == 3);

	check("quoted delimiters", root.eval_call_expression("strlen(\"a,b(c)\")", r) == 0 &&
		r.value.i == 6);

	check("escaped quote", root.eval_call_expression("strlen(\"a\\\"b\")", r) == 0 &&
		r.value.i == 3);

	check("grouped parenthesis", root.eval_call_expression("strlen((\"abc\"))", r) == 0 &&
		r.value.i == 3);

	std::vector<Cexpr_value> pos;
	pos.push_back(Cexpr_value::makeString("hello"));
	check("positional $1", root.eval_call_expression("strlen($1)", r, pos) == 0 &&
		r.value.i == 5);
	check("positional out of range", root.eval_call_expression("strlen($2)", r, pos) == -1);

	check("positional in printf", root.eval_call_expression("printf(\"%s\", $1)", r, pos) == 0 &&
		r.output == "hello");

	CEcho echo;
	root.addMe(&echo);
	check("any Object callable", root.eval_call_expression("echo($1)", r, pos) == 0 &&
		r.status == 0 && r.value.type == cexpr_string && r.value.s == "hello");

	check("Clibc direct eval", libc.eval_call_expression("strlen(\"xy\")", r) == 0 &&
		r.value.i == 2);

	check("missing close rejected", root.eval_call_expression("strlen(\"x\"", r) == -1);
	check("trailing junk rejected", root.eval_call_expression("strlen(\"x\") trailing", r) == -1);
	check("bare identifier rejected", root.eval_call_expression("strlen(x)", r) == -1);
	check("unknown alias rejected", root.eval_call_expression("no_such(\"x\")", r) == -2);
	check("bytes positional accepted", root.eval_call_expression("strlen($1)", r,
		{ Cexpr_value::makeBytes(std::vector<unsigned char>(3, 'x')) }) == 0 && r.value.u == 3);
	check("uint value type", Cexpr_value::makeUInt(7).type == cexpr_uint && Cexpr_value::makeUInt(7).i == 7);
	check("handle value type", Cexpr_value::makeHandle(9).type == cexpr_handle && Cexpr_value::makeHandle(9).i == 9);
	check("outputs field default empty", r.outputs.empty());
	check("hex integer 0x1e", root.eval_call_expression("printf(\"%d\", 0x1e)", r) == 0 && r.output == "30");
	check("hex integer 0xdead", root.eval_call_expression("printf(\"%d\", 0xdead)", r) == 0 && r.output == "57005");
	check("hex float 0x1p4", root.eval_call_expression("printf(\"%.1f\", 0x1p4)", r) == 0 && r.output == "16.0");
	check("real exponent still real", root.eval_call_expression("abs(1e3)", r) == 0 &&
		r.value.type == cexpr_real && r.value.r == 1000.0L);

	std::cout << "EXPR pass=" << (checks - fails) << " fail=" << fails << "\n";
	return fails == 0 ? 0 : 1;
}
