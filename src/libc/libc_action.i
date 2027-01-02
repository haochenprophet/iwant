#ifndef LIBC_ACTION_I
#define LIBC_ACTION_I

// Clibc action table.  Only libc_cli.cpp includes this file; the last row is
// the all-zero anchor and is counted by LIBC_ACTION_COUNT.
#include "libc_action.h"

Action libc_action[] = {
	{ (int)LibcActionClass::help, (ACTION_T)LibcAction::help, EatcionRelation::equal, nullptr, (char *)"help", (char *)LIBC_HELP_HELP },
	{ (int)LibcActionClass::help, (ACTION_T)LibcAction::help, EatcionRelation::equal, nullptr, (char *)"-h", (char *)LIBC_HELP_HELP },
	{ (int)LibcActionClass::help, (ACTION_T)LibcAction::help, EatcionRelation::equal, nullptr, (char *)"--help", (char *)LIBC_HELP_HELP },
	{ (int)LibcActionClass::query, (ACTION_T)LibcAction::list, EatcionRelation::equal, nullptr, (char *)"list", (char *)LIBC_LIST_HELP },
	{ (int)LibcActionClass::query, (ACTION_T)LibcAction::describe, EatcionRelation::equal, nullptr, (char *)"describe", (char *)LIBC_DESCRIBE_HELP },
	{ (int)LibcActionClass::query, (ACTION_T)LibcAction::resolve, EatcionRelation::equal, nullptr, (char *)"resolve", (char *)LIBC_RESOLVE_HELP },
	{ (int)LibcActionClass::invoke, (ACTION_T)LibcAction::call, EatcionRelation::equal, nullptr, (char *)"call", (char *)LIBC_CALL_HELP },
	{ (int)LibcActionClass::run, (ACTION_T)LibcAction::exec, EatcionRelation::equal, nullptr, (char *)"exec", (char *)LIBC_EXEC_HELP },
	{ (int)LibcActionClass::analyze, (ACTION_T)LibcAction::scan, EatcionRelation::equal, nullptr, (char *)"scan", (char *)LIBC_SCAN_HELP },
	{ (int)LibcActionClass::analyze, (ACTION_T)LibcAction::check, EatcionRelation::equal, nullptr, (char *)"check", (char *)LIBC_CHECK_HELP },
	{ (int)LibcActionClass::query, (ACTION_T)LibcAction::policy, EatcionRelation::equal, nullptr, (char *)"policy", (char *)LIBC_POLICY_HELP },
	{ (int)LibcActionClass::run, (ACTION_T)LibcAction::bench, EatcionRelation::equal, nullptr, (char *)"bench", (char *)LIBC_BENCH_HELP },
	{ (int)LibcActionClass::query, (ACTION_T)LibcAction::functions, EatcionRelation::equal, nullptr, (char *)"functions", (char *)LIBC_FUNCTIONS_HELP },
	//end:0 is the table end anchor
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },
};

#define LIBC_ACTION_COUNT (sizeof(libc_action) / sizeof(Action))

#endif // LIBC_ACTION_I
