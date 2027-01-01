#ifndef LIBC_INTERP_H
#define LIBC_INTERP_H

#include "libc_policy.h"
#include "libc_registry.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace n_libc {

	struct ClibcInterpOptions
	{
		ClibcPolicy policy;
		size_t max_steps;//expression nodes + calls (default 100000)
		size_t max_depth;//nested call/expression depth (default 64)
		size_t max_output;//printed/captured output bytes (default 1 MiB)
		size_t max_variables;//variables per script (default 256)
		size_t max_value_bytes;//string/bytes value size limit (default 1 MiB)
		bool trace;//record call trace

		ClibcInterpOptions() :policy(), max_steps(100000), max_depth(64),
			max_output(1024u * 1024u), max_variables(256),
			max_value_bytes(1024u * 1024u), trace(false) {}
	};

	struct ClibcInterpResult
	{
		int status;//0 ok, -1 parse/runtime/policy error
		int err;//errno-style detail (0 for syntax/policy)
		size_t line;//1-based error position
		size_t column;
		size_t steps;
		std::string output;//print output + captured call output (printf etc.)
		std::string print_output;//only the print statement output (already not on stdout)
		std::string error;
		LibcValue value;//value of the last statement
		std::map<std::string, LibcValue> variables;
		std::vector<std::string> trace;

		ClibcInterpResult() :status(-1), err(0), line(0), column(0), steps(0) {}
	};

	//Straight-line script interpreter over the typed libc registry.
	//
	//  let x = abs(-7);            // declare/assign a variable
	//  print strlen("hello");      // print a value
	//  printf("%d %s", x, "ok");   // call any bound libc alias; its output is captured
	//
	// Grammar: statements separated by ';' or newline; let/assignment/print/expression;
	// C-like expressions with + - * / %, comparisons, && || !, unary +/-, nested calls,
	// int/uint/real/string/char/bool/null literals, // and /* */ comments.
	// Builtins (not in the libc catalog): bytes(n), bytes_hex(s), hex(v), len(v),
	// type(v), int(v), uint(v), real(v), str(v), bool(v).
	// No control flow (if/while) in R6; the interpreter fails closed on policy denials.
	class ClibcInterpreter
	{
	public:
		static int run(const std::string &script, ClibcRegistry &registry,
			ClibcInterpResult &result,
			const ClibcInterpOptions &options = ClibcInterpOptions());
	};

}

using namespace n_libc;

#endif
