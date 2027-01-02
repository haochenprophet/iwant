#include "libc.h"
#include "libc_action.i"
#include "libc_format.h"
#include "libc_interp.h"
#include "libc_policy.h"
#include "libc_scan.h"
#include "libc_scanner.h"

#include <cerrno>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace n_libc {

namespace {

static std::string json_escape(const std::string &in)
{
	std::ostringstream os;

	for (size_t i = 0; i < in.size(); ++i)
	{
		unsigned char c = (unsigned char)in[i];

		switch (c)
		{
		case '\\': os << "\\\\"; break;
		case '"': os << "\\\""; break;
		case '\n': os << "\\n"; break;
		case '\r': os << "\\r"; break;
		case '\t': os << "\\t"; break;
		default:
			if (c < 0x20)
			{
				char buf[8];

				std::snprintf(buf, sizeof(buf), "\\u%04x", c);
				os << buf;
			}
			else os << (char)c;
			break;
		}
	}
	return os.str();
}

static std::string hex_of(const std::vector<unsigned char> &b)
{
	static const char *digits = "0123456789abcdef";
	std::string out;

	for (size_t i = 0; i < b.size(); ++i)
	{
		out.push_back(digits[b[i] >> 4]);
		out.push_back(digits[b[i] & 15]);
	}
	return out;
}

static bool parse_hex(const std::string &s, std::vector<unsigned char> &out, std::string &err)
{
	if (s.size() % 2 != 0) { err = "hex string must have even length"; return false; }
	out.clear();
	for (size_t i = 0; i < s.size(); i += 2)
	{
		int hi = -1;
		int lo = -1;

		for (int k = 0; k < 2; ++k)
		{
			char c = s[i + k];
			int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;

			if (k == 0) hi = v;
			else lo = v;
		}
		if (hi < 0 || lo < 0) { err = "hex string has a non-hex digit"; return false; }
		out.push_back((unsigned char)(hi * 16 + lo));
	}
	return true;
}

static std::string value_json(const LibcValue &v)
{
	std::ostringstream os;
	std::string t = v.typeName();

	os << "{\"type\":\"" << t << "\"";
	switch (v.type)
	{
	case libc_int: os << ",\"value\":" << v.i; break;
	case libc_uint: os << ",\"value\":" << v.u; break;
	case libc_real: os << ",\"value\":" << (double)v.r; break;
	case libc_bool: os << ",\"value\":" << (v.i ? "true" : "false"); break;
	case libc_string: os << ",\"value\":\"" << json_escape(v.s) << "\""; break;
	case libc_bytes: os << ",\"hex\":\"" << hex_of(v.b) << "\""; break;
	case libc_handle: os << ",\"id\":" << v.i; break;
	case libc_void:
	default: break;
	}
	os << "}";
	return os.str();
}

static std::string cli_value_text(const LibcValue &v)
{
	if (v.type == libc_uint) return std::to_string(v.u);
	if (v.type == libc_int) return std::to_string(v.i);
	return v.describe();
}

static std::string result_json(int rc, const LibcResult &r)
{
	std::ostringstream os;

	os << "{\"status\":" << r.status << ",\"err\":" << r.err << ",\"rc\":" << rc
		<< ",\"value\":" << value_json(r.value) << ",\"output\":\"" << json_escape(r.output) << "\"";
	if (!r.outputs.empty())
	{
		os << ",\"outputs\":[";
		for (size_t i = 0; i < r.outputs.size(); ++i)
		{
			if (i != 0) os << ",";
			os << value_json(r.outputs[i]);
		}
		os << "]";
	}
	os << "}";
	return os.str();
}

static bool read_text_file(const std::string &path, std::string &out, std::string &err)
{
	std::ifstream in(path.c_str(), std::ios::binary);

	if (!in) { err = "cannot open file: " + path; return false; }
	std::ostringstream os;

	os << in.rdbuf();
	if (in.bad()) { err = "cannot read file: " + path; return false; }
	out = os.str();
	if (out.size() > 16u * 1024u * 1024u) { err = "file too large (>16MiB): " + path; return false; }
	return true;
}

static void print_help(std::ostream &os)
{
	os << "libc CLI - typed super-libc inspector, caller and script runner\n\n";
	os << "Usage: libc <command> [options]\n\n";
	os << "  help                       " << LIBC_HELP_HELP << "\n";
	os << "  list [package] [--callable] [--json]   " << LIBC_LIST_HELP << "\n";
	os << "  describe <alias> [--json]  " << LIBC_DESCRIBE_HELP << "\n";
	os << "  resolve <alias> [args...]  " << LIBC_RESOLVE_HELP << "\n";
	os << "  call <alias> [args...]     " << LIBC_CALL_HELP << "\n";
	os << "  exec --file F|--script S   " << LIBC_EXEC_HELP << "\n";
	os << "  scan --file F|--text T     " << LIBC_SCAN_HELP << "\n";
	os << "  check --file F|--text T    " << LIBC_CHECK_HELP << "\n";
	os << "  policy [--json]            " << LIBC_POLICY_HELP << "\n";
	os << "  bench [--iters N] [--json] " << LIBC_BENCH_HELP << "\n";
	os << "  functions [--json]         " << LIBC_FUNCTIONS_HELP << "\n";
	os << "  <function> [typed args]    call a registered/libc function directly, e.g. libc abs --int -7\n\n";
	os << "Typed args: --int N --uint N --real X --str S --bool 0|1 --bytes-hex HEX --handle ID\n";
	os << "Examples:\n";
	os << "  libc call abs --int -7\n";
	os << "  libc call format --str \"%05d\" --int 7\n";
	os << "  libc exec --script 'let b = bytes(8); strcpy(b, \"abc\"); print hex(strcpy(b, \"abc\"));'\n";
	os << "  libc scan --text 'printf(\"%d\", strlen(\"hi\"));' --json\n";
}

static bool parse_typed_value(const std::string &flag, const std::string &text, LibcValue &out, std::string &err)
{
	char *ep = nullptr;

	errno = 0;
	if (flag == "--int")
	{
		long long v = std::strtoll(text.c_str(), &ep, 0);

		if (ep == text.c_str() || *ep != '\0' || errno == ERANGE) { err = "bad --int value: " + text; return false; }
		out = LibcValue::makeInt(v);
		return true;
	}
	if (flag == "--uint")
	{
		unsigned long long v = std::strtoull(text.c_str(), &ep, 0);

		if (ep == text.c_str() || *ep != '\0' || errno == ERANGE) { err = "bad --uint value: " + text; return false; }
		out = LibcValue::makeUInt(v);
		return true;
	}
	if (flag == "--real")
	{
		long double v = std::strtold(text.c_str(), &ep);

		if (ep == text.c_str() || *ep != '\0') { err = "bad --real value: " + text; return false; }
		out = LibcValue::makeReal(v);
		return true;
	}
	if (flag == "--str" || flag == "--string")
	{
		out = LibcValue::makeString(text);
		return true;
	}
	if (flag == "--bool")
	{
		if (text == "1" || text == "true" || text == "yes") { out = LibcValue::makeBool(true); return true; }
		if (text == "0" || text == "false" || text == "no") { out = LibcValue::makeBool(false); return true; }
		err = "bad --bool value: " + text;
		return false;
	}
	if (flag == "--handle")
	{
		long long v = std::strtoll(text.c_str(), &ep, 10);

		if (ep == text.c_str() || *ep != '\0' || v < 0) { err = "bad --handle value: " + text; return false; }
		out = LibcValue::makeHandle(v);
		return true;
	}
	if (flag == "--bytes-hex" || flag == "--bytes")
	{
		std::vector<unsigned char> b;

		if (!parse_hex(text, b, err)) return false;
		out = LibcValue::makeBytes(b);
		return true;
	}
	err = "unknown typed argument: " + flag;
	return false;
}

static bool parse_typed_args(const std::vector<std::string> &args, std::vector<LibcValue> &values, std::string &err)
{
	values.clear();
	for (size_t i = 0; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--int" || a == "--uint" || a == "--real" || a == "--str" || a == "--string" ||
			a == "--bool" || a == "--handle" || a == "--bytes-hex" || a == "--bytes")
		{
			if (i + 1 >= args.size()) { err = "missing value for " + a; return false; }
			LibcValue v;

			if (!parse_typed_value(a, args[++i], v, err)) return false;
			values.push_back(v);
			continue;
		}
		err = "expected typed argument (--int/--uint/--real/--str/--bool/--bytes-hex/--handle), got: " + a;
		return false;
	}
	return true;
}

static bool parse_alias_typed(const std::vector<std::string> &args, std::string &alias,
	std::vector<LibcValue> &values, bool &json, std::string &err)
{
	alias.clear();
	values.clear();
	json = false;
	for (size_t i = 0; i < args.size();)
	{
		const std::string &a = args[i];

		if (a == "--json") { json = true; ++i; continue; }
		if (a == "--int" || a == "--uint" || a == "--real" || a == "--str" || a == "--string" ||
			a == "--bool" || a == "--handle" || a == "--bytes-hex" || a == "--bytes")
		{
			if (i + 1 >= args.size()) { err = "missing value for " + a; return false; }
			LibcValue v;

			if (!parse_typed_value(a, args[i + 1], v, err)) return false;
			values.push_back(v);
			i += 2;
			continue;
		}
		if (a.compare(0, 2, "--") == 0) { err = "unknown option: " + a; return false; }
		if (!alias.empty()) { err = "expected typed argument (--int/--uint/--real/--str/--bool/--bytes-hex/--handle), got: " + a; return false; }
		alias = a;
		++i;
	}
	if (alias.empty()) { err = "missing alias"; return false; }
	return true;
}

static bool split_flags(const std::vector<std::string> &args, std::vector<std::string> &rest,
	std::vector<std::string> &flags, const std::vector<std::string> &takes_value, std::string &err)
{
	rest.clear();
	flags.clear();
	for (size_t i = 0; i < args.size(); ++i)
	{
		const std::string &a = args[i];
		bool value_flag = false;

		for (size_t k = 0; k < takes_value.size(); ++k)
		{
			if (a == takes_value[k]) { value_flag = true; break; }
		}
		if (value_flag)
		{
			if (i + 1 >= args.size()) { err = "missing value for " + a; return false; }
			flags.push_back(a);
			flags.push_back(args[++i]);
		}
		else if (a.compare(0, 2, "--") == 0) flags.push_back(a);
		else rest.push_back(a);
	}
	return true;
}

static bool has_flag(const std::vector<std::string> &flags, const std::string &name)
{
	for (size_t i = 0; i < flags.size(); ++i) if (flags[i] == name) return true;
	return false;
}

static bool flag_value(const std::vector<std::string> &flags, const std::string &name, std::string &out)
{
	for (size_t i = 0; i + 1 < flags.size(); ++i)
	{
		if (flags[i] == name) { out = flags[i + 1]; return true; }
	}
	return false;
}

static int cli_list(ClibcRegistry &reg, const std::vector<std::string> &args)
{
	std::vector<std::string> rest;
	std::vector<std::string> flags;
	std::string err;

	if (!split_flags(args, rest, flags, {}, err)) { std::cerr << err << "\n"; return 2; }
	bool json = has_flag(flags, "--json");
	bool callable = has_flag(flags, "--callable");
	const char *pkg = rest.empty() ? nullptr : rest[0].c_str();

	std::cout << reg.list(pkg, nullptr, callable, json);
	if (!json) std::cout << "\n";
	return 0;
}

static int cli_describe(ClibcRegistry &reg, const std::vector<std::string> &args)
{
	std::vector<std::string> rest;
	std::vector<std::string> flags;
	std::string err;

	if (!split_flags(args, rest, flags, {}, err)) { std::cerr << err << "\n"; return 2; }
	if (rest.size() != 1) { std::cerr << "usage: describe <alias> [--json]\n"; return 2; }
	bool json = has_flag(flags, "--json");

	if (reg.find_all(rest[0].c_str()).empty())
	{
		std::cerr << "unknown alias: " << rest[0] << "\n";
		return 1;
	}
	std::cout << reg.describe(rest[0].c_str(), json);
	if (!json) std::cout << "\n";
	return 0;
}

static int cli_resolve(ClibcRegistry &reg, const std::vector<std::string> &args)
{
	std::string alias;
	std::vector<LibcValue> values;
	bool json = false;
	std::string err;

	if (!parse_alias_typed(args, alias, values, json, err)) { std::cerr << err << "\n"; return 2; }
	const LibcSignature *sig = reg.find(alias.c_str(), values);

	if (sig == nullptr)
	{
		std::vector<const LibcSignature *> all = reg.find_all(alias.c_str());

		if (all.empty()) std::cerr << "unknown alias: " << alias << "\n";
		else
		{
			std::cerr << "no matching overload for " << alias << "; candidates:\n";
			for (size_t i = 0; i < all.size(); ++i)
				std::cerr << "  [" << reg.match_score(*all[i], values) << "] " << reg.signature_text(*all[i]) << "\n";
		}
		return 1;
	}
	if (json)
	{
		std::cout << "{\"alias\":\"" << json_escape(sig->alias) << "\",\"signature\":\""
			<< json_escape(reg.signature_text(*sig)) << "\",\"callable\":"
			<< (sig->thunk != nullptr ? "true" : "false") << ",\"score\":"
			<< reg.match_score(*sig, values) << "}\n";
	}
	else
	{
		std::cout << reg.signature_text(*sig) << "\n";
		std::cout << "callable=" << (sig->thunk != nullptr ? "true" : "false")
			<< " score=" << reg.match_score(*sig, values) << "\n";
	}
	return 0;
}

static int cli_call(ClibcRegistry &reg, const std::vector<std::string> &args)
{
	std::string alias;
	std::vector<LibcValue> values;
	bool json = false;
	std::string err;

	if (!parse_alias_typed(args, alias, values, json, err)) { std::cerr << err << "\n"; return 2; }
	LibcResult r;
	int rc = reg.invoke(alias.c_str(), values, r);

	if (json)
	{
		std::cout << result_json(rc, r) << "\n";
	}
	else if (rc != 0)
	{
		std::cerr << "call failed: alias=" << alias << " status=" << r.status << " errno=" << r.err << "\n";
	}
	else if (r.value.type != libc_void)
	{
		std::cout << cli_value_text(r.value) << "\n";
	}
	return rc == 0 ? 0 : 1;
}

static bool read_input(const std::vector<std::string> &rest, const std::vector<std::string> &flags,
	std::string &text, std::string &err)
{
	std::string path;
	std::string literal;

	if (flag_value(flags, "--file", path))
	{
		if (path == "-")
		{
			std::ostringstream os;

			os << std::cin.rdbuf();
			text = os.str();
			return true;
		}
		return read_text_file(path, text, err);
	}
	if (flag_value(flags, "--text", literal)) { text = literal; return true; }
	if (!rest.empty()) { text = rest[0]; return true; }
	err = "missing input: use --file PATH or --text TEXT";
	return false;
}

static int cli_scan(ClibcRegistry &reg, const std::vector<std::string> &args)
{
	std::vector<std::string> rest;
	std::vector<std::string> flags;
	std::string err;

	if (!split_flags(args, rest, flags, { "--file", "--text", "--mode", "--max" }, err))
	{
		std::cerr << err << "\n";
		return 2;
	}
	std::string text;

	if (!read_input(rest, flags, text, err)) { std::cerr << err << "\n"; return 2; }
	ClibcScannerOptions opt;
	std::string mode;

	if (flag_value(flags, "--mode", mode))
	{
		if (mode == "code") opt.mode = libc_scan_code;
		else if (mode == "raw") opt.mode = libc_scan_raw;
		else if (mode == "strings") opt.mode = libc_scan_strings;
		else { std::cerr << "bad --mode: " << mode << " (code|raw|strings)\n"; return 2; }
	}
	opt.require_call = has_flag(flags, "--calls");
	opt.include_descriptors = !has_flag(flags, "--no-descriptors");
	std::string max_text;

	if (flag_value(flags, "--max", max_text))
	{
		char *ep = nullptr;
		unsigned long long v = std::strtoull(max_text.c_str(), &ep, 10);

		if (ep == max_text.c_str() || *ep != '\0' || v == 0) { std::cerr << "bad --max value\n"; return 2; }
		opt.max_matches = (size_t)v;
	}
	std::vector<ClibcScanMatch> matches = ClibcScanner::scan(text, reg, opt);

	if (has_flag(flags, "--json")) std::cout << ClibcScanner::to_json(matches) << "\n";
	else std::cout << ClibcScanner::to_text(matches);
	return 0;
}

static int cli_check(ClibcRegistry &reg, const std::vector<std::string> &args)
{
	std::vector<std::string> rest;
	std::vector<std::string> flags;
	std::string err;

	if (!split_flags(args, rest, flags, { "--file", "--text" }, err)) { std::cerr << err << "\n"; return 2; }
	std::string text;

	if (!read_input(rest, flags, text, err)) { std::cerr << err << "\n"; return 2; }
	ClibcScannerOptions opt;

	opt.mode = libc_scan_code;
	opt.require_call = true;
	std::vector<ClibcScanMatch> matches = ClibcScanner::scan(text, reg, opt);
	size_t callable = 0;
	size_t unbound = 0;

	for (size_t i = 0; i < matches.size(); ++i)
	{
		if (matches[i].callable) ++callable;
		else ++unbound;
	}
	bool json = has_flag(flags, "--json");
	bool strict = has_flag(flags, "--strict");

	if (json)
	{
		std::ostringstream clean;

		clean << "{\"calls\":" << matches.size() << ",\"callable\":" << callable
			<< ",\"unbound\":" << unbound << ",\"strict\":" << (strict ? "true" : "false") << ",\"matches\":[";
		for (size_t i = 0; i < matches.size(); ++i)
		{
			if (i != 0) clean << ",";
			clean << "{\"alias\":\"" << json_escape(matches[i].alias) << "\",\"line\":" << matches[i].line
				<< ",\"column\":" << matches[i].column << ",\"callable\":"
				<< (matches[i].callable ? "true" : "false") << "}";
		}
		clean << "]}\n";
		std::cout << clean.str();
	}
	else
	{
		for (size_t i = 0; i < matches.size(); ++i)
		{
			std::cout << (matches[i].callable ? "OK " : "UNBOUND ") << matches[i].line << ":"
				<< matches[i].column << " " << matches[i].alias << "\n";
		}
		std::cout << "calls=" << matches.size() << " callable=" << callable << " unbound=" << unbound << "\n";
	}
	return (strict && unbound > 0) ? 1 : 0;
}

static bool policy_allow_flag(const std::string &f, ClibcPolicy &policy)
{
	if (f == "--allow-all") { policy = ClibcPolicy::allow_all(); return true; }
	if (f == "--allow-default") { policy = ClibcPolicy::safe_default(); return true; }
	if (f == "--allow-fs") { policy.enable_name("fs-read"); policy.enable_name("fs-write"); return true; }
	if (f == "--allow-fs-read") return policy.enable_name("fs-read");
	if (f == "--allow-fs-write") return policy.enable_name("fs-write");
	if (f == "--allow-env") return policy.enable_name("env");
	if (f == "--allow-process") return policy.enable_name("process");
	if (f == "--allow-unsafe") return policy.enable_name("unsafe");
	return false;
}

static int cli_exec(ClibcRegistry &reg, const std::vector<std::string> &args)
{
	std::vector<std::string> rest;
	std::vector<std::string> flags;
	std::string err;

	if (!split_flags(args, rest, flags, { "--file", "--script" }, err)) { std::cerr << err << "\n"; return 2; }
	std::string script;
	std::string path;

	if (flag_value(flags, "--file", path))
	{
		if (!read_text_file(path, script, err)) { std::cerr << err << "\n"; return 2; }
	}
	else if (flag_value(flags, "--script", script))
	{
		/* script comes from the flag value */
	}
	else { std::cerr << "usage: exec (--file PATH | --script TEXT) [--allow-*] [--trace] [--json]\n"; return 2; }
	ClibcInterpOptions opt;

	for (size_t i = 0; i < flags.size(); ++i)
	{
		const std::string &f = flags[i];

		if (f == "--file" || f == "--script") { ++i; continue; }
		if (f == "--json" || f == "--trace") continue;
		if (!policy_allow_flag(f, opt.policy))
		{
			std::cerr << "unknown exec flag: " << f << "\n";
			return 2;
		}
	}
	opt.trace = has_flag(flags, "--trace");
	ClibcInterpResult r;
	int rc = ClibcInterpreter::run(script, reg, r, opt);

	reg.handles().release_all();
	if (has_flag(flags, "--json"))
	{
		std::ostringstream os;

		os << "{\"status\":" << r.status << ",\"err\":" << r.err << ",\"steps\":" << r.steps
			<< ",\"line\":" << r.line << ",\"column\":" << r.column << ",\"output\":\""
			<< json_escape(r.output) << "\",\"error\":\"" << json_escape(r.error)
			<< "\",\"value\":" << value_json(r.value) << ",\"variables\":{";
		size_t vi = 0;
		for (std::map<std::string, LibcValue>::const_iterator it = r.variables.begin(); it != r.variables.end(); ++it)
		{
			if (vi++ != 0) os << ",";
			os << "\"" << json_escape(it->first) << "\":" << value_json(it->second);
		}
		os << "},\"trace\":[";
		for (size_t i = 0; i < r.trace.size(); ++i)
		{
			if (i != 0) os << ",";
			os << "\"" << json_escape(r.trace[i]) << "\"";
		}
		os << "]}\n";
		std::cout << os.str();
	}
	else
	{
		std::cout << r.print_output;
		if (rc != 0) std::cerr << r.error << "\n";
	}
	return rc == 0 ? 0 : 1;
}

static int cli_policy(const std::vector<std::string> &args)
{
	bool json = false;

	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == "--json") json = true;
		else { std::cerr << "usage: policy [--json]\n"; return 2; }
	}
	ClibcPolicy p;
	static const char *names[] = {
		"pure", "memory", "stdio", "fs-read", "fs-write", "process", "env", "time",
		"locale", "stateful", "unsafe", "variadic", "out", "resource", "wide",
		"deprecated", "nondeterministic", "io"
	};

	if (json)
	{
		std::ostringstream os;

		os << "{\"mask\":" << p.allow_mask << ",\"flags\":{";
		for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
		{
			unsigned int bit = 0;

			ClibcPolicy::name_to_bit(names[i], bit);
			if (i != 0) os << ",";
			os << "\"" << names[i] << "\":" << (p.allows(bit) ? "true" : "false");
		}
		os << "}}\n";
		std::cout << os.str();
	}
	else
	{
		std::cout << p.describe() << "\n";
		for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
		{
			unsigned int bit = 0;

			ClibcPolicy::name_to_bit(names[i], bit);
			std::cout << "  " << (p.allows(bit) ? "allow " : "deny  ") << names[i] << "\n";
		}
	}
	return 0;
}

static int cli_functions(ClibcFunctionHub &hub, ClibcRegistry &reg, const std::vector<std::string> &args)
{
	bool json = false;

	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == "--json") { json = true; continue; }
		std::cerr << "usage: functions [--json]\n";
		return 2;
	}
	std::cout << hub.list(&reg, json);
	if (!json) std::cout << "\n";
	return 0;
}

static int cli_bench(ClibcRegistry &reg, const std::vector<std::string> &args)
{
	size_t iters = 5000;
	bool json = false;

	for (size_t i = 0; i < args.size(); ++i)
	{
		if (args[i] == "--json") { json = true; continue; }
		if (args[i] == "--iters" && i + 1 < args.size())
		{
			char *ep = nullptr;
			unsigned long long v = std::strtoull(args[i + 1].c_str(), &ep, 10);

			if (ep == args[i + 1].c_str() || *ep != '\0' || v == 0 || v > 10000000ULL)
			{
				std::cerr << "bad --iters value\n";
				return 2;
			}
			iters = (size_t)v;
			++i;
			continue;
		}
		std::cerr << "usage: bench [--iters N] [--json]\n";
		return 2;
	}
	typedef std::chrono::steady_clock Clock;
	long long checksum = 0;
	std::string out;
	ClibcScanResult sr;
	ClibcInterpResult ir;
	LibcResult lr;
	std::vector<LibcValue> sqrt_args(1, LibcValue::makeReal(9.0L));
	ClibcInterpOptions iopt;
	Clock::time_point t0;
	Clock::time_point t1;
	double find_s = 0;
	double invoke_s = 0;
	double format_s = 0;
	double scan_s = 0;
	double interp_s = 0;
	double handle_s = 0;

	t0 = Clock::now();
	for (size_t i = 0; i < iters; ++i)
	{
		const LibcSignature *sig = reg.find("sqrt", sqrt_args);

		if (sig == nullptr) { std::cerr << "bench: find failed\n"; return 1; }
		checksum += 1;
	}
	t1 = Clock::now();
	find_s = std::chrono::duration<double>(t1 - t0).count();
	t0 = Clock::now();
	for (size_t i = 0; i < iters; ++i)
	{
		if (reg.invoke("sqrt", sqrt_args, lr) != 0 || std::fabs((double)lr.value.r - 3.0) > 1e-9)
		{
			std::cerr << "bench: invoke failed\n";
			return 1;
		}
		checksum += (long long)(lr.value.r * 1000.0);
	}
	t1 = Clock::now();
	invoke_s = std::chrono::duration<double>(t1 - t0).count();
	t0 = Clock::now();
	for (size_t i = 0; i < iters; ++i)
	{
		std::vector<LibcValue> fa;

		fa.push_back(LibcValue::makeInt(42));
		fa.push_back(LibcValue::makeString("ab"));
		fa.push_back(LibcValue::makeReal(2.5L));
		fa.push_back(LibcValue::makeUInt(255));
		int err = 0;
		int n = ClibcFormat::format("%05d|%-4s|%.1f|%#x", fa, out, &err);

		if (n != 19 || out != "00042|ab  |2.5|0xff") { std::cerr << "bench: format failed\n"; return 1; }
		checksum += n;
	}
	t1 = Clock::now();
	format_s = std::chrono::duration<double>(t1 - t0).count();
	t0 = Clock::now();
	for (size_t i = 0; i < iters; ++i)
	{
		int err = 0;
		int n = ClibcScan::scan("12 -34 abc 3.5", "%d %d %s %lf", sr, &err);

		if (n != 4 || sr.values[0].i != 12 || sr.values[1].i != -34 || sr.values[2].s != "abc")
		{
			std::cerr << "bench: scan failed\n";
			return 1;
		}
		checksum += sr.values[0].i + sr.values[1].i - 4;//12 -34 -4 = -26
	}
	t1 = Clock::now();
	scan_s = std::chrono::duration<double>(t1 - t0).count();
	t0 = Clock::now();
	for (size_t i = 0; i < iters; ++i)
	{
		if (ClibcInterpreter::run("let x = abs(-7); print x;", reg, ir, iopt) != 0 || ir.output != "7\n")
		{
			std::cerr << "bench: interp failed\n";
			return 1;
		}
		checksum += (long long)ir.output.size();
	}
	t1 = Clock::now();
	interp_s = std::chrono::duration<double>(t1 - t0).count();
	/* Handle lookup: keep 256 live memory handles and look up the middle one. */
	{
		std::vector<long long> ids;
		long long target;

		for (int i = 0; i < 256; ++i) ids.push_back(reg.handles().allocate_memory(8));
		target = ids[128];
		t0 = Clock::now();
		for (size_t i = 0; i < iters; ++i)
		{
			if (reg.handles().lookup(target, libc_handle_memory) == nullptr)
			{
				std::cerr << "bench: handle lookup failed\n";
				return 1;
			}
			checksum += 1;
		}
		t1 = Clock::now();
		handle_s = std::chrono::duration<double>(t1 - t0).count();
		reg.handles().release_all();
	}
	// per-iter checksum = 1 + 3000 + 19 + (12-34-4=-26) + 2 + 1 = 2997
	if (checksum != (long long)(iters * 2997))
	{
		std::cerr << "bench: checksum mismatch " << checksum << "\n";
		return 1;
	}
	double inv = (double)iters;

	if (json)
	{
		std::cout << std::fixed << std::setprecision(1)
			<< "{\"iters\":" << iters << ",\"checksum\":" << checksum
			<< ",\"registry_find_ops_per_sec\":" << (find_s > 0 ? inv / find_s : 0.0)
			<< ",\"registry_invoke_ops_per_sec\":" << (invoke_s > 0 ? inv / invoke_s : 0.0)
			<< ",\"format_ops_per_sec\":" << (format_s > 0 ? inv / format_s : 0.0)
			<< ",\"scan_ops_per_sec\":" << (scan_s > 0 ? inv / scan_s : 0.0)
			<< ",\"interp_ops_per_sec\":" << (interp_s > 0 ? inv / interp_s : 0.0)
			<< ",\"handle_lookup_ops_per_sec\":" << (handle_s > 0 ? inv / handle_s : 0.0) << "}\n";
	}
	else
	{
		std::cout << "iters=" << iters << " checksum=" << checksum << "\n";
		std::cout << "  registry_find   " << std::fixed << std::setprecision(0)
			<< (find_s > 0 ? inv / find_s : 0.0) << " ops/s\n";
		std::cout << "  registry_invoke " << (invoke_s > 0 ? inv / invoke_s : 0.0) << " ops/s\n";
		std::cout << "  format          " << (format_s > 0 ? inv / format_s : 0.0) << " ops/s\n";
		std::cout << "  scan            " << (scan_s > 0 ? inv / scan_s : 0.0) << " ops/s\n";
		std::cout << "  interp          " << (interp_s > 0 ? inv / interp_s : 0.0) << " ops/s\n";
		std::cout << "  handle_lookup   " << (handle_s > 0 ? inv / handle_s : 0.0) << " ops/s\n";
	}
	return 0;
}

} // namespace

int Clibc::deal_cmd(int argc, char *argv[])
{
	std::vector<std::string> args;

	if (argc < 2)
	{
		print_help(std::cout);
		return 0;
	}
	for (int i = 2; i < argc; ++i) args.push_back(argv[i]);
	ACTION_T a = this->get_action(libc_action, (int)LIBC_ACTION_COUNT, argv[1]);

	switch (a)
	{
	case (ACTION_T)LibcAction::help:
		print_help(std::cout);
		return 0;
	case (ACTION_T)LibcAction::list:
		return cli_list(this->registry, args);
	case (ACTION_T)LibcAction::describe:
		return cli_describe(this->registry, args);
	case (ACTION_T)LibcAction::resolve:
		return cli_resolve(this->registry, args);
	case (ACTION_T)LibcAction::call:
		return cli_call(this->registry, args);
	case (ACTION_T)LibcAction::exec:
		return cli_exec(this->registry, args);
	case (ACTION_T)LibcAction::scan:
		return cli_scan(this->registry, args);
	case (ACTION_T)LibcAction::check:
		return cli_check(this->registry, args);
	case (ACTION_T)LibcAction::policy:
		return cli_policy(args);
	case (ACTION_T)LibcAction::bench:
		return cli_bench(this->registry, args);
	case (ACTION_T)LibcAction::functions:
		return cli_functions(this->functions_, this->registry, args);
	default:
	{
		//Function-name CLI association: a registered function (libc or runtime)
		//can be called directly by its name, e.g. `libc abs --int -7` or
		//`libc libc_add --int 2 --int 3`, without the `call` verb.
		if (!this->registry.find_all(argv[1]).empty() || this->functions_.has(argv[1]))
		{
			std::vector<std::string> call_args;

			call_args.push_back(argv[1]);
			for (size_t i = 0; i < args.size(); ++i) call_args.push_back(args[i]);
			return cli_call(this->registry, call_args);
		}
		std::cerr << "unknown libc command or function: " << argv[1] << "\n";
		print_help(std::cerr);
		return 2;
	}
	}
}

} // namespace n_libc

#ifndef LIBC_CLI_TEST
#define LIBC_CLI_TEST 0//1
#endif

#if LIBC_CLI_TEST
int main(int argc, char *argv[])
{
	n_libc::Clibc cli;

	return cli.deal_cmd(argc, argv);
}
#endif
