#include "libc.h"
#include "libc_g_code.i"
#include "cstdio/fwrite.h"
#include "math/abs.h"
#include "string/memcpy.h"
#include "string/strlen.h"
#include <cerrno>
#include <cstdio>
#include <cstring>

static int thunk_strlen(const std::vector<LibcValue> &args, LibcResult &result)
{
	if (args.size() != 1 || (args[0].type != libc_string && args[0].type != libc_bytes))
		return -1;
	if (args[0].type == libc_string)
		result.value = LibcValue::makeUInt(Cstrlen::strlen_c(args[0].s.c_str()));
	else
		result.value = LibcValue::makeUInt(Cstrlen::strlen_c(
			reinterpret_cast<const char *>(args[0].b.data())));
	result.status = 0;
	return 0;
}

static int thunk_memcpy(const std::vector<LibcValue> &args, LibcResult &result)
{
	if (args.size() != 3 || args[0].type != libc_bytes)
		return -1;
	const std::vector<unsigned char> &src =
		args[1].type == libc_string ?
		std::vector<unsigned char>(args[1].s.begin(), args[1].s.end()) : args[1].b;
	size_t n = args[2].type == libc_uint ? (size_t)args[2].u : (size_t)args[2].i;
	if (args[1].type != libc_bytes && args[1].type != libc_string) return -1;
	if (n > args[0].b.size() || n > src.size()) return -1;
	std::vector<unsigned char> dst = args[0].b;
	Cmemcpy::memcpy_c(dst.data(), src.data(), n);
	dst.resize(n);
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

/* Minimal printf formatter for the sample registry: %d %i %u %ld %lld %f %g %s %c %% */
static int format_printf(const std::string &fmt, const std::vector<LibcValue> &args,
	size_t first, std::string &out)
{
	size_t arg = first;
	for (size_t i = 0; i < fmt.size(); ++i)
	{
		if (fmt[i] != '%') { out.push_back(fmt[i]); continue; }
		if (i + 1 < fmt.size() && fmt[i + 1] == '%') { out.push_back('%'); ++i; continue; }

		size_t start = i;
		size_t j = i + 1;
		while (j < fmt.size() && std::strchr("#0- +'I", fmt[j])) ++j;
		if (j < fmt.size() && fmt[j] == '*') return -1;
		while (j < fmt.size() && fmt[j] >= '0' && fmt[j] <= '9') ++j;
		if (j < fmt.size() && fmt[j] == '.')
		{
			++j;
			while (j < fmt.size() && fmt[j] >= '0' && fmt[j] <= '9') ++j;
		}
		std::string length;
		if (j + 1 < fmt.size() && (fmt[j] == 'l' || fmt[j] == 'h'))
		{
			length.push_back(fmt[j]);
			++j;
			if (j < fmt.size() && fmt[j] == length[0]) { length.push_back(fmt[j]); ++j; }
		}
		if (j >= fmt.size() || arg >= args.size()) return -1;

		char conv = fmt[j];
		std::string spec = fmt.substr(start, j - start + 1);
		char buf[512];
		int n = -1;
		const LibcValue &v = args[arg];
		if (conv == 'd' || conv == 'i')
		{
			if (length == "ll") n = std::snprintf(buf, sizeof buf, spec.c_str(), v.i);
			else if (length == "l") n = std::snprintf(buf, sizeof buf, spec.c_str(), (long)v.i);
			else n = std::snprintf(buf, sizeof buf, spec.c_str(), (int)v.i);
		}
		else if (conv == 'u')
		{
			if (length == "ll") n = std::snprintf(buf, sizeof buf, spec.c_str(), v.u);
			else if (length == "l") n = std::snprintf(buf, sizeof buf, spec.c_str(), (unsigned long)v.u);
			else n = std::snprintf(buf, sizeof buf, spec.c_str(), (unsigned)v.u);
		}
		else if (conv == 'f' || conv == 'g' || conv == 'e' || conv == 'E')
		{
			n = std::snprintf(buf, sizeof buf, spec.c_str(), (double)v.r);
		}
		else if (conv == 's')
		{
			n = std::snprintf(buf, sizeof buf, spec.c_str(), v.s.c_str());
		}
		else if (conv == 'c')
		{
			n = std::snprintf(buf, sizeof buf, spec.c_str(), (int)v.i);
		}
		else
		{
			return -1;
		}
		if (n < 0) return -1;
		if ((size_t)n >= sizeof buf) n = (int)sizeof buf - 1;
		out.append(buf, (size_t)n);
		++arg;
		i = j;
	}
	return (int)out.size();
}

static int thunk_printf(const std::vector<LibcValue> &args, LibcResult &result)
{
	if (args.empty() || args[0].type != libc_string) return -1;
	std::string out;
	int n = format_printf(args[0].s, args, 1, out);
	if (n < 0) return -1;
	// Route the final byte stream through the cstdio wrapper, not raw printf.
	Cfwrite::fwrite_c(out.data(), 1, out.size(), stdout);
	result.output = out;
	result.value = LibcValue::makeInt(n);
	result.status = 0;
	return 0;
}

static int thunk_abs(const std::vector<LibcValue> &args, LibcResult &result)
{
	if (args.size() != 1) return -1;
	if (args[0].type == libc_int)
	{
		result.value = LibcValue::makeInt(Cabs::abs_c((int)args[0].i));
		result.status = 0;
		return 0;
	}
	if (args[0].type == libc_real)
	{
		result.value = LibcValue::makeReal(Cabs::abs_c((double)args[0].r));
		result.status = 0;
		return 0;
	}
	return -1;
}

ClibcRegistry::ClibcRegistry()
{
	this->add({ "strlen", "string.h", 1, false, libc_string, true, thunk_strlen });
	this->add({ "memcpy", "string.h", 3, false, libc_bytes, true, thunk_memcpy });
	this->add({ "printf", "stdio.h", 1, true, libc_string, true, thunk_printf });
	this->add({ "abs", "stdlib.h", 1, false, libc_int, true, thunk_abs });
	this->add({ "abs", "math.h", 1, false, libc_real, true, thunk_abs });
}

void ClibcRegistry::add(const LibcSignature &sig)
{
	this->sigs.push_back(sig);
}

const LibcSignature *ClibcRegistry::find(const char *alias, const std::vector<LibcValue> &args) const
{
	if (alias == nullptr) return nullptr;
	for (size_t i = 0; i < this->sigs.size(); ++i)
	{
		const LibcSignature &s = this->sigs[i];
		if (std::strcmp(s.alias, alias) != 0) continue;
		if (s.variadic)
		{
			if (args.size() < (size_t)s.argc) continue;
		}
		else if (args.size() != (size_t)s.argc) continue;
		if (s.typed_arg0 && !args.empty() && args[0].type != s.arg0_type) continue;
		return &s;
	}
	return nullptr;
}

int ClibcRegistry::invoke(const char *alias, const std::vector<LibcValue> &args, LibcResult &result) const
{
	result = LibcResult();
	const LibcSignature *sig = this->find(alias, args);
	if (sig == nullptr) { result.status = -1; return -1; }
	errno = 0;
	int rc = sig->thunk(args, result);
	result.err = errno;
	result.status = rc;
	return rc;
}

int Clibc::my_init(void *p)
{
	this->name = "Clibc";
	this->alias = "libc";
	return 0;
}

Clibc::Clibc()
{
	this->my_init();
}

Clibc::~Clibc()
{
}

static LibcValue to_libc(const Cexpr_value &v)
{
	switch (v.type)
	{
	case cexpr_int: return LibcValue::makeInt(v.i);
	case cexpr_real: return LibcValue::makeReal(v.r);
	case cexpr_bool: return LibcValue::makeInt(v.b ? 1 : 0);
	case cexpr_string: return LibcValue::makeString(v.s);
	default: return LibcValue();
	}
}

static Cexpr_value from_libc(const LibcValue &v)
{
	switch (v.type)
	{
	case libc_int: return Cexpr_value::makeInt(v.i);
	case libc_uint: return Cexpr_value::makeInt((long long)v.u);
	case libc_real: return Cexpr_value::makeReal(v.r);
	case libc_string: return Cexpr_value::makeString(v.s);
	default: return Cexpr_value();
	}
}

bool Clibc::can_call_expression(const std::string &alias,
	const std::vector<Cexpr_value> &args) const
{
	std::vector<LibcValue> values;
	for (size_t i = 0; i < args.size(); ++i) values.push_back(to_libc(args[i]));
	return this->registry.find(alias.c_str(), values) != nullptr;
}

int Clibc::invoke_call_expression(const std::string &alias,
	const std::vector<Cexpr_value> &args, Cexpr_result &result)
{
	std::vector<LibcValue> values;
	for (size_t i = 0; i < args.size(); ++i) values.push_back(to_libc(args[i]));
	LibcResult lr;
	int rc = this->registry.invoke(alias.c_str(), values, lr);
	result.status = lr.status;
	result.err = lr.err;
	result.output = lr.output;
	result.value = from_libc(lr.value);
	return rc;
}
