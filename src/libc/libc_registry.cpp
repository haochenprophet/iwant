#include "libc_registry.h"
#include "libc_bindings.h"

#include <cerrno>
#include <climits>
#include <cstring>
#include <sstream>

#include <cstdio>

namespace n_libc {

static const char *libc_type_name(LibcType type)
{
	switch (type)
	{
	case libc_int: return "int";
	case libc_uint: return "uint";
	case libc_real: return "real";
	case libc_bool: return "bool";
	case libc_string: return "string";
	case libc_bytes: return "bytes";
	case libc_handle: return "handle";
	case libc_void:
	default: return "void";
	}
}

static std::string libc_escape(const std::string &in)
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
			if (c < 0x20 || c >= 0x7f) os << "\\u00" << "0123456789abcdef"[c >> 4] << "0123456789abcdef"[c & 15];
			else os << (char)c;
			break;
		}
	}
	return os.str();
}

bool LibcValue::isNull() const
{
	switch (this->type)
	{
	case libc_void: return true;
	case libc_handle: return this->i == 0;
	case libc_string: return this->s.empty();
	case libc_bytes: return this->b.empty();
	case libc_int: return this->i == 0;
	case libc_uint: return this->u == 0;
	case libc_real: return this->r == 0;
	case libc_bool: return !this->i;
	default: return true;
	}
}

bool LibcValue::isIntegral() const
{
	return this->type == libc_int || this->type == libc_uint || this->type == libc_bool ||
		this->type == libc_handle;
}

bool LibcValue::isNumber() const
{
	return this->isIntegral() || this->type == libc_real;
}

bool LibcValue::isStringLike() const
{
	return this->type == libc_string || this->type == libc_bytes;
}

long long LibcValue::asInt() const
{
	switch (this->type)
	{
	case libc_int: return this->i;
	case libc_uint: return (long long)this->u;
	case libc_bool: return this->i ? 1 : 0;
	case libc_handle: return this->i;
	case libc_real: return (long long)this->r;
	default: return 0;
	}
}

unsigned long long LibcValue::asUInt() const
{
	switch (this->type)
	{
	case libc_uint: return this->u;
	case libc_int: return (unsigned long long)this->i;
	case libc_bool: return this->i ? 1 : 0;
	case libc_handle: return (unsigned long long)this->i;
	case libc_real: return (unsigned long long)this->r;
	default: return 0;
	}
}

long double LibcValue::asReal() const
{
	switch (this->type)
	{
	case libc_real: return this->r;
	case libc_int: return (long double)this->i;
	case libc_uint: return (long double)this->u;
	case libc_bool: return this->i ? 1.0L : 0.0L;
	case libc_handle: return (long double)this->i;
	default: return 0.0L;
	}
}

std::string LibcValue::asString() const
{
	if (this->type == libc_string) return this->s;
	if (this->type == libc_bytes) return std::string(this->b.begin(), this->b.end());
	return std::string();
}

std::vector<unsigned char> LibcValue::asBytes() const
{
	if (this->type == libc_bytes) return this->b;
	if (this->type == libc_string) return std::vector<unsigned char>(this->s.begin(), this->s.end());
	return std::vector<unsigned char>();
}

bool LibcValue::asBool() const
{
	return !this->isNull();
}

std::string LibcValue::typeName() const
{
	return libc_type_name(this->type);
}

std::string LibcValue::describe() const
{
	std::ostringstream os;

	switch (this->type)
	{
	case libc_int: os << this->i; break;
	case libc_uint: os << this->u << "u"; break;
	case libc_real: os << (double)this->r; break;
	case libc_bool: os << (this->i ? "true" : "false"); break;
	case libc_string: os << "\"" << libc_escape(this->s) << "\""; break;
	case libc_bytes:
		os << "bytes[" << this->b.size() << "]";
		if (!this->b.empty())
		{
			os << ":";
			for (size_t i = 0; i < this->b.size() && i < 32; ++i)
			{
				os << "0123456789abcdef"[this->b[i] >> 4] << "0123456789abcdef"[this->b[i] & 15];
			}
			if (this->b.size() > 32) os << "...";
		}
		break;
	case libc_handle: os << "handle(" << this->i << ")"; break;
	default: os << "void"; break;
	}
	return os.str();
}

static bool coerce_value(const LibcParam &param, const LibcValue &in, LibcValue &out)
{
	out = in;
	if (param.type == in.type) return true;
	switch (param.type)
	{
	case libc_int:
		if (in.type == libc_uint)
		{
			if (in.u > (unsigned long long)INT_MAX) return false;
			out = LibcValue::makeInt((long long)in.u);
			return true;
		}
		if (in.type == libc_bool) { out = LibcValue::makeInt(in.i ? 1 : 0); return true; }
		if (in.type == libc_handle) { out = LibcValue::makeInt(in.i); return true; }
		return false;
	case libc_uint:
		if (in.type == libc_int)
		{
			if (in.i < 0) return false;
			out = LibcValue::makeUInt((unsigned long long)in.i);
			return true;
		}
		if (in.type == libc_bool) { out = LibcValue::makeUInt(in.i ? 1u : 0u); return true; }
		return false;
	case libc_real:
		if (in.type == libc_int || in.type == libc_uint || in.type == libc_bool)
		{
			out = LibcValue::makeReal(in.asReal());
			return true;
		}
		return false;
	case libc_string:
		if (in.type == libc_bytes) { out = LibcValue::makeString(in.asString()); return true; }
		return false;
	case libc_bytes:
		if (in.type == libc_string) { out = LibcValue::makeBytes(in.asBytes()); return true; }
		return false;
	case libc_bool:
		if (in.type == libc_int || in.type == libc_uint)
		{
			out = LibcValue::makeBool(in.asInt() != 0);
			return true;
		}
		return false;
	case libc_handle:
		return in.type == libc_handle;
	case libc_void:
	default:
		return false;
	}
}

static bool type_accepts(LibcType expected, LibcType actual, int *score)
{
	if (expected == actual)
	{
		*score = 0;
		return true;
	}
	switch (expected)
	{
	case libc_int:
		if (actual == libc_uint || actual == libc_bool || actual == libc_handle) { *score = 1; return true; }
		return false;
	case libc_uint:
		if (actual == libc_int || actual == libc_bool) { *score = 1; return true; }
		return false;
	case libc_real:
		if (actual == libc_int || actual == libc_uint || actual == libc_bool) { *score = 2; return true; }
		return false;
	case libc_string:
		if (actual == libc_bytes) { *score = 1; return true; }
		return false;
	case libc_bytes:
		if (actual == libc_string) { *score = 1; return true; }
		return false;
	case libc_bool:
		if (actual == libc_int || actual == libc_uint) { *score = 1; return true; }
		return false;
	case libc_handle:
		return false;
	case libc_void:
	default:
		return false;
	}
}

unsigned int ClibcRegistry::match_score(const LibcSignature &sig, const std::vector<LibcValue> &args)
{
	unsigned int score = 0;
	int n = sig.argc;

	if (sig.thunk == nullptr) return 0xffffffffu;
	if (sig.argc < 0) return 0xffffffffu;
	if (sig.variadic)
	{
		if (args.size() < (size_t)n) return 0xffffffffu;
	}
	else if (args.size() != (size_t)n)
	{
		return 0xffffffffu;
	}
	if (n > 0 && sig.params == nullptr)
	{
		//A bound non-variadic signature must declare its params for typed
		//resolution; a variadic signature may omit params only when argc==0.
		if (!sig.variadic) return 0xffffffffu;
	}
	for (int i = 0; i < n; ++i)
	{
		int s = 0;

		if (!type_accepts(sig.params[i].type, args[(size_t)i].type, &s)) return 0xffffffffu;
		score += (unsigned int)s + (sig.params[i].mode == libc_arg_in ? 0u : 1u);
	}
	if (sig.variadic)
	{
		for (size_t i = (size_t)n; i < args.size(); ++i)
		{
			if (args[i].type == libc_void) return 0xffffffffu;
		}
	}
	return score;
}

ClibcRegistry::ClibcRegistry()
{
	libc_register_all(*this);
}

void ClibcRegistry::add(const LibcSignature &sig)
{
	this->sigs.push_back(sig);
}

const LibcSignature *ClibcRegistry::find(const char *alias, const std::vector<LibcValue> &args,
	const char *header, const char *package) const
{
	if (alias == nullptr) return nullptr;
	const LibcSignature *best = nullptr;
	unsigned int best_score = 0xffffffffu;
	size_t best_index = 0;

	for (size_t i = 0; i < this->sigs.size(); ++i)
	{
		const LibcSignature &s = this->sigs[i];

		if (std::strcmp(s.alias, alias) != 0) continue;
		if (header != nullptr && (s.header == nullptr || std::strcmp(s.header, header) != 0)) continue;
		if (package != nullptr && (s.package == nullptr || std::strcmp(s.package, package) != 0)) continue;
		unsigned int score = match_score(s, args);

		if (score == 0xffffffffu) continue;
		if (best == nullptr || score < best_score || (score == best_score && i < best_index))
		{
			best = &s;
			best_score = score;
			best_index = i;
		}
	}
	return best;
}

std::vector<const LibcSignature *> ClibcRegistry::find_all(const char *alias,
	const char *header, const char *package) const
{
	std::vector<const LibcSignature *> out;

	if (alias == nullptr) return out;
	for (size_t i = 0; i < this->sigs.size(); ++i)
	{
		const LibcSignature &s = this->sigs[i];

		if (std::strcmp(s.alias, alias) != 0) continue;
		if (header != nullptr && (s.header == nullptr || std::strcmp(s.header, header) != 0)) continue;
		if (package != nullptr && (s.package == nullptr || std::strcmp(s.package, package) != 0)) continue;
		out.push_back(&s);
	}
	return out;
}

int ClibcRegistry::invoke(const char *alias, const std::vector<LibcValue> &args,
	LibcResult &result, const char *header, const char *package)
{
	result = LibcResult();
	const LibcSignature *sig = this->find(alias, args, header, package);

	if (sig == nullptr)
	{
		result.status = -1;
		result.err = ENOENT;
		return -1;
	}
	LibcContext ctx;
	std::vector<LibcValue> coerced = args;

	ctx.handles = &this->handles_;
	ctx.max_output = 16u * 1024u * 1024u;
	/* Canonicalise fixed arguments exactly once so thunks can rely on the
	   declared parameter types (W9: find/invoke/can_call consistency). */
	for (int i = 0; i < sig->argc && i < (int)coerced.size(); ++i)
	{
		LibcValue cv;

		if (!coerce_value(sig->params[i], coerced[(size_t)i], cv))
		{
			result.status = -1;
			result.err = EINVAL;
			return -1;
		}
		coerced[(size_t)i] = cv;
	}
	errno = 0;
	int rc = sig->thunk(coerced, result, &ctx);
	if (!result.err_captured) result.err = errno;
	if (rc == 0)
	{
		if (result.status < 0) result.status = 0;
	}
	else
	{
		if (result.status == 0 || result.status < 0) result.status = rc;
	}
	return rc;
}

size_t ClibcRegistry::bound_size() const
{
	size_t n = 0;

	for (size_t i = 0; i < this->sigs.size(); ++i)
	{
		if (this->sigs[i].thunk != nullptr) ++n;
	}
	return n;
}

std::string ClibcRegistry::value_text(const LibcValue &v) const
{
	return v.describe();
}

std::string ClibcRegistry::signature_text(const LibcSignature &sig) const
{
	std::ostringstream os;

	os << sig.alias << "(";
	for (int i = 0; i < sig.argc; ++i)
	{
		if (i != 0) os << ", ";
		if (sig.params != nullptr)
		{
			os << libc_type_name(sig.params[i].type) << " " << (sig.params[i].name ? sig.params[i].name : "");
		}
		else os << "...";
	}
	if (sig.variadic)
	{
		if (sig.argc != 0) os << ", ";
		os << "...";
	}
	os << ") -> " << libc_type_name(sig.ret_type);
	if (sig.header != nullptr) os << "  [" << sig.header << "]";
	if (sig.package != nullptr) os << " pkg=" << sig.package;
	if (sig.thunk == nullptr) os << " (descriptor-only)";
	return os.str();
}

std::string ClibcRegistry::describe(const char *alias, bool json) const
{
	std::ostringstream os;
	std::vector<const LibcSignature *> list = this->find_all(alias);

	if (json)
	{
		os << "{\"alias\":\"" << (alias ? libc_escape(alias) : "") << "\",\"signatures\":[";
		for (size_t i = 0; i < list.size(); ++i)
		{
			const LibcSignature &s = *list[i];
			if (i != 0) os << ",";
			os << "{\"signature\":\"" << libc_escape(this->signature_text(s)) << "\"";
			os << ",\"header\":\"" << (s.header ? libc_escape(s.header) : "") << "\"";
			os << ",\"package\":\"" << (s.package ? libc_escape(s.package) : "") << "\"";
			os << ",\"category\":\"" << (s.category ? libc_escape(s.category) : "") << "\"";
			os << ",\"callable\":" << (s.thunk != nullptr ? "true" : "false");
			os << ",\"flags\":" << s.flags;
			os << ",\"ret_type\":\"" << libc_type_name(s.ret_type) << "\"";
			os << ",\"argc\":" << s.argc << ",\"variadic\":" << (s.variadic ? "true" : "false");
			os << "}";
		}
		os << "]}";
		return os.str();
	}
	os << "alias: " << (alias ? alias : "") << " (" << list.size() << " signature(s))\n";
	for (size_t i = 0; i < list.size(); ++i)
	{
		os << "  " << this->signature_text(*list[i]) << "\n";
	}
	if (list.empty()) os << "  (unknown)\n";
	return os.str();
}

std::string ClibcRegistry::list(const char *package, const char *category,
	bool callable_only, bool json) const
{
	std::ostringstream os;
	size_t shown = 0;

	if (json) os << "[";
	for (size_t i = 0; i < this->sigs.size(); ++i)
	{
		const LibcSignature &s = this->sigs[i];

		if (callable_only && s.thunk == nullptr) continue;
		if (package != nullptr && (s.package == nullptr || std::strcmp(s.package, package) != 0)) continue;
		if (category != nullptr && (s.category == nullptr || std::strcmp(s.category, category) != 0)) continue;
		if (json)
		{
			if (shown != 0) os << ",";
			os << "{\"alias\":\"" << libc_escape(s.alias) << "\",\"header\":\"" << libc_escape(s.header ? s.header : "")
				<< "\",\"package\":\"" << libc_escape(s.package ? s.package : "")
				<< "\",\"category\":\"" << libc_escape(s.category ? s.category : "")
				<< "\",\"callable\":" << (s.thunk != nullptr ? "true" : "false")
				<< ",\"flags\":" << s.flags << "}";
		}
		else
		{
			os << (s.thunk != nullptr ? "call " : "desc ") << s.alias << "  " << this->signature_text(s) << "\n";
		}
		++shown;
	}
	if (json) os << "]";
	return os.str();
}

void libc_register_all(ClibcRegistry &reg)
{
	libc_register_native(reg);
	libc_register_auto(reg);
}

}
