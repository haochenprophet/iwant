#ifndef LIBC_ACTION_H
#define LIBC_ACTION_H

#include "action/action_type.h"

// Clibc command bits.  libc_action.i is the single command table for the
// libc CLI; each row maps one word (or alias) to a bit.
namespace n_libc {

	enum class LibcActionClass
	{
		none = 0,
		help = 1,
		query = 2,
		invoke = 3,
		analyze = 4,
		run = 5,
	};

	enum class LibcAction : unsigned long long
	{
		none = 0,
		help = 1ull << 0,
		list = 1ull << 1,
		describe = 1ull << 2,
		resolve = 1ull << 3,
		call = 1ull << 4,
		exec = 1ull << 5,
		scan = 1ull << 6,
		check = 1ull << 7,
		policy = 1ull << 8,
		bench = 1ull << 9,
		functions = 1ull << 10,
	};

}

#define LIBC_HELP_HELP "Show libc CLI help"
#define LIBC_LIST_HELP "List catalog signatures: list [package] [--callable] [--json]"
#define LIBC_DESCRIBE_HELP "Describe an alias: describe <alias> [--json]"
#define LIBC_RESOLVE_HELP "Resolve overloads: resolve <alias> [--int|--uint|--real|--str|--bool|--bytes-hex|--handle V]..."
#define LIBC_CALL_HELP "Call a bound alias: call <alias> [typed args...] [--json]"
#define LIBC_EXEC_HELP "Run a libc script: exec (--file PATH | --script TEXT) [--allow-fs-read] [--allow-fs-write] [--allow-env] [--allow-process] [--allow-unsafe] [--allow-all] [--trace] [--json]"
#define LIBC_SCAN_HELP "Scan symbols: scan (--file PATH | --text TEXT) [--mode code|raw|strings] [--calls] [--no-descriptors] [--json]"
#define LIBC_CHECK_HELP "Audit calls: check (--file PATH | --text TEXT) [--strict] [--json]"
#define LIBC_POLICY_HELP "Show the default capability policy: policy [--json]"
#define LIBC_BENCH_HELP "Run micro-benchmarks: bench [--iters N] [--json]"
#define LIBC_FUNCTIONS_HELP "List runtime functions (compiled by name): functions [--json]"

#endif
