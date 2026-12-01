#include "keyword_value.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace n_keyword {

	Cvalue::Cvalue()
	{
		this->kind = ValueKind::none;
		this->b = false;
		this->i = 0;
		this->d = 0.0;
		this->fn = nullptr;
	}

	Cvalue::~Cvalue()
	{
	}

	Cvalue Cvalue::make_none()
	{
		Cvalue v;
		return v;
	}

	Cvalue Cvalue::make_bool(bool v)
	{
		Cvalue r;
		r.kind = ValueKind::boolean;
		r.b = v;
		return r;
	}

	Cvalue Cvalue::make_int(long long v)
	{
		Cvalue r;
		r.kind = ValueKind::integer;
		r.i = v;
		return r;
	}

	Cvalue Cvalue::make_real(double v)
	{
		Cvalue r;
		r.kind = ValueKind::real;
		r.d = v;
		return r;
	}

	Cvalue Cvalue::make_string(const std::string &v)
	{
		Cvalue r;
		r.kind = ValueKind::string;
		r.s = v;
		return r;
	}

	Cvalue Cvalue::make_array()
	{
		Cvalue r;
		r.kind = ValueKind::array;
		return r;
	}

	Cvalue Cvalue::make_object()
	{
		Cvalue r;
		r.kind = ValueKind::object;
		return r;
	}

	Cvalue Cvalue::make_function(void *fn)
	{
		Cvalue r;
		r.kind = ValueKind::function;
		r.fn = fn;
		return r;
	}

	Cvalue Cvalue::make_pointer(const std::string &name)
	{
		Cvalue r;
		r.kind = ValueKind::pointer;
		r.s = name;
		return r;
	}

	Cvalue Cvalue::make_reference(const std::string &name)
	{
		Cvalue r;
		r.kind = ValueKind::reference;
		r.s = name;
		return r;
	}

	bool Cvalue::is_none() const
	{
		return this->kind == ValueKind::none;
	}

	bool Cvalue::is_number() const
	{
		return this->kind == ValueKind::integer || this->kind == ValueKind::real;
	}

	bool Cvalue::as_bool() const
	{
		switch (this->kind)
		{
		case ValueKind::none: return false;
		case ValueKind::boolean: return this->b;
		case ValueKind::integer: return this->i != 0;
		case ValueKind::real: return this->d != 0.0;
		case ValueKind::string: return !this->s.empty();
		case ValueKind::array: return !this->items.empty();
		case ValueKind::object: return !this->fields.empty();
		case ValueKind::function: return this->fn != nullptr;
		case ValueKind::pointer: return !this->s.empty();
		case ValueKind::reference: return !this->s.empty();
		}
		return false;
	}

	long long Cvalue::as_int() const
	{
		switch (this->kind)
		{
		case ValueKind::boolean: return this->b ? 1 : 0;
		case ValueKind::integer: return this->i;
		case ValueKind::real: return (long long)this->d;
		case ValueKind::string: return (long long)strtoll(this->s.c_str(), nullptr, 10);
		default: return 0;
		}
	}

	double Cvalue::as_real() const
	{
		switch (this->kind)
		{
		case ValueKind::boolean: return this->b ? 1.0 : 0.0;
		case ValueKind::integer: return (double)this->i;
		case ValueKind::real: return this->d;
		case ValueKind::string: return strtod(this->s.c_str(), nullptr);
		default: return 0.0;
		}
	}

	std::string Cvalue::as_string() const
	{
		return this->to_string();
	}

	size_t Cvalue::size() const
	{
		if (this->kind == ValueKind::string) return this->s.size();
		if (this->kind == ValueKind::array) return this->items.size();
		if (this->kind == ValueKind::object) return this->fields.size();
		return 0;
	}

	const char *Cvalue::type_name() const
	{
		switch (this->kind)
		{
		case ValueKind::none: return "none";
		case ValueKind::boolean: return "bool";
		case ValueKind::integer: return "int";
		case ValueKind::real: return "real";
		case ValueKind::string: return "string";
		case ValueKind::array: return "array";
		case ValueKind::object: return "object";
		case ValueKind::function: return "function";
		case ValueKind::pointer: return "pointer";
		case ValueKind::reference: return "reference";
		}
		return "none";
	}

	std::string Cvalue::to_string() const
	{
		char buf[64];
		size_t i;

		switch (this->kind)
		{
		case ValueKind::none: return "none";
		case ValueKind::boolean: return this->b ? "true" : "false";
		case ValueKind::integer:
			snprintf(buf, sizeof(buf), "%lld", this->i);
			return std::string(buf);
		case ValueKind::real:
			snprintf(buf, sizeof(buf), "%g", this->d);
			return std::string(buf);
		case ValueKind::string: return this->s;
		case ValueKind::array:
			{
				std::string out = "[";
				for (i = 0; i < this->items.size(); ++i)
				{
					if (i) out += ", ";
					out += this->items[i].to_string();
				}
				out += "]";
				return out;
			}
		case ValueKind::object:
			{
				std::string out = "{";
				std::map<std::string, Cvalue>::const_iterator it;
				bool first = true;
				for (it = this->fields.begin(); it != this->fields.end(); ++it)
				{
					if (!first) out += ", ";
					first = false;
					out += it->first;
					out += ": ";
					out += it->second.to_string();
				}
				out += "}";
				return out;
			}
		case ValueKind::function: return "<function>";
		case ValueKind::pointer: return "*" + this->s;
		case ValueKind::reference: return "&" + this->s;
		}
		return "none";
	}

	void Cvalue::clear()
	{
		this->kind = ValueKind::none;
		this->b = false;
		this->i = 0;
		this->d = 0.0;
		this->s.clear();
		this->items.clear();
		this->fields.clear();
		this->fn = nullptr;
	}
}

//#define VALUE_TEST 0//1
#if VALUE_TEST
#include <stdio.h>
int main()
{
	Cvalue v = Cvalue::make_int(42);
	printf("value=%s\n", v.to_string().c_str());
	return v.as_int() == 42 ? 0 : 1;
}
#endif
