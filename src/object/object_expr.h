#ifndef OBJECT_EXPR_H
#define OBJECT_EXPR_H

#include <string>
#include <vector>

namespace n_object {

	enum Cexpr_type
	{
		cexpr_none = 0,
		cexpr_int,
		cexpr_real,
		cexpr_bool,
		cexpr_string
	};

	struct Cexpr_value
	{
		Cexpr_type type;
		long long i;
		long double r;
		bool b;
		std::string s;

		Cexpr_value() :type(cexpr_none), i(0), r(0), b(false) {}

		static Cexpr_value makeInt(long long v)
		{
			Cexpr_value x; x.type = cexpr_int; x.i = v; return x;
		}
		static Cexpr_value makeReal(long double v)
		{
			Cexpr_value x; x.type = cexpr_real; x.r = v; return x;
		}
		static Cexpr_value makeBool(bool v)
		{
			Cexpr_value x; x.type = cexpr_bool; x.b = v; return x;
		}
		static Cexpr_value makeString(const std::string &v)
		{
			Cexpr_value x; x.type = cexpr_string; x.s = v; return x;
		}
	};

	struct Cexpr_result
	{
		int status;
		int err;
		Cexpr_value value;
		std::string output;
		Cexpr_result() :status(-1), err(0) {}
	};

	enum Cexpr_node_kind
	{
		cexpr_literal = 0,
		cexpr_call,
		cexpr_position
	};

	struct Cexpr_node
	{
		Cexpr_node_kind kind;
		Cexpr_value value;
		std::string alias;
		std::vector<Cexpr_node> args;
		int position;

		Cexpr_node() :kind(cexpr_literal), position(0) {}

		static Cexpr_node makeCall(const std::string &name)
		{
			Cexpr_node n; n.kind = cexpr_call; n.alias = name; return n;
		}
		static Cexpr_node makePosition(int pos)
		{
			Cexpr_node n; n.kind = cexpr_position; n.position = pos; return n;
		}
	};

	class Cexpr_parser
	{
	public:
		// Parse "alias '(' args ')'" with nested calls, quoted strings,
		// comments and $1/$2 positional placeholders.
		static int parse(const std::string &text, Cexpr_node &out, std::string *error = nullptr);
	};
}

using namespace n_object;

#endif
