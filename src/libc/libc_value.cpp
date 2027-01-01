#include "libc_registry.h"

#include <sstream>

namespace n_libc {

static const char *libc_value_type_name(LibcType type)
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

static std::string libc_value_escape(const std::string &in)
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
	return libc_value_type_name(this->type);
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
	case libc_string: os << "\"" << libc_value_escape(this->s) << "\""; break;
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


}
