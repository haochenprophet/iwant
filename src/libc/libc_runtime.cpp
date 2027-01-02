//R11 built-in runtime functions: compiled functions callable by name from the
//CLI (directly or via `call`) and from interpreter scripts.  Modules can add
//more with LIBC_REGISTER_FUNCTION / LIBC_REGISTER_VARIADIC_FUNCTION.
#include "libc_function.h"

#include <cerrno>
#include <climits>
#include <cstring>
#include <string>

namespace n_libc {

namespace {

static int rt_version(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)args;
	(void)ctx;
	result.value = LibcValue::makeString("libc-r11");
	result.err = 0;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int rt_echo(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)ctx;
	if (args.size() != 1 || !args[0].isStringLike()) { errno = EINVAL; return -1; }
	result.value = LibcValue::makeString(args[0].asString());
	result.err = 0;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int rt_add(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)ctx;
	if (args.size() != 2 || !args[0].isIntegral() || !args[1].isIntegral()) { errno = EINVAL; return -1; }
	long long a = args[0].asInt();
	long long b = args[1].asInt();

	if ((b > 0 && a > LLONG_MAX - b) || (b < 0 && a < LLONG_MIN - b)) { errno = ERANGE; return -1; }
	result.value = LibcValue::makeInt(a + b);
	result.err = 0;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int rt_upper(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)ctx;
	if (args.size() != 1 || !args[0].isStringLike()) { errno = EINVAL; return -1; }
	std::string s = args[0].asString();

	for (size_t i = 0; i < s.size(); ++i)
	{
		if (s[i] >= 'a' && s[i] <= 'z') s[i] = (char)(s[i] - 'a' + 'A');
	}
	result.value = LibcValue::makeString(s);
	result.err = 0;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int rt_functions(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)args;
	std::string out = "[]";

	if (ctx != nullptr && ctx->registry != nullptr)
		out = ctx->registry->list("runtime", nullptr, false, true);
	result.value = LibcValue::makeString(out);
	result.err = 0;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

//Dynamic function-name dispatch: libc_call("name", args...).  Only functions
//without dangerous capability flags may be reached from scripts; recursion is
//bounded to 16 nested libc_call frames.
static int rt_call(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	static thread_local int depth = 0;

	if (args.empty() || args[0].type != libc_string) { errno = EINVAL; return -1; }
	if (ctx == nullptr || ctx->registry == nullptr) { errno = ENOSYS; return -1; }
	std::string name = args[0].s;
	std::vector<LibcValue> rest(args.begin() + 1, args.end());
	const LibcSignature *sig = ctx->registry->find(name.c_str(), rest);

	if (sig == nullptr) { errno = ENOENT; return -1; }
	const unsigned int dangerous = libc_flag_fs_read | libc_flag_fs_write | libc_flag_process |
		libc_flag_env | libc_flag_unsafe;

	if ((sig->flags & dangerous) != 0) { errno = EPERM; return -1; }
	if (depth >= 16) { errno = EOVERFLOW; return -1; }
	LibcResult inner;
	int rc;

	++depth;
	rc = ctx->registry->invoke(name.c_str(), rest, inner);
	--depth;
	result.output = inner.output;
	result.outputs = inner.outputs;
	if (rc != 0)
	{
		result.value = inner.value;
		result.status = -1;
		result.err = inner.err != 0 ? inner.err : EINVAL;
		result.err_captured = true;
		errno = result.err;
		return -1;
	}
	result.value = inner.value;
	result.status = 0;
	result.err = inner.err;
	result.err_captured = true;
	return 0;
}

static const LibcParam rt_params_name[] = { { libc_string, libc_arg_in, "name" } };
static const LibcParam rt_params_str[] = { { libc_string, libc_arg_in, "s" } };
static const LibcParam rt_params_two_int[] = {
	{ libc_int, libc_arg_in, "a" }, { libc_int, libc_arg_in, "b" }
};

}

LIBC_REGISTER_FUNCTION(libc_version, 0, nullptr, libc_string, rt_version, libc_flag_pure,
	"runtime libc version string");
LIBC_REGISTER_FUNCTION(libc_echo, 1, rt_params_str, libc_string, rt_echo, libc_flag_pure,
	"echo one string argument");
LIBC_REGISTER_FUNCTION(libc_add, 2, rt_params_two_int, libc_int, rt_add, libc_flag_pure,
	"checked integer addition");
LIBC_REGISTER_FUNCTION(libc_upper, 1, rt_params_str, libc_string, rt_upper, libc_flag_pure,
	"ASCII uppercase a string");
LIBC_REGISTER_FUNCTION(libc_functions, 0, nullptr, libc_string, rt_functions, libc_flag_pure,
	"runtime function catalog as JSON");
LIBC_REGISTER_VARIADIC_FUNCTION(libc_call, 1, rt_params_name, libc_void, rt_call,
	libc_flag_io | libc_flag_nondeterministic,
	"dynamic function-name call (safe functions only; 16 levels)");

}
