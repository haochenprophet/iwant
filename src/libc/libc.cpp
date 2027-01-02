#include "libc.h"
#include "libc_g_code.i"

#include <cstddef>

namespace n_libc {

static LibcValue to_libc(const Cexpr_value &v)
{
	switch (v.type)
	{
	case cexpr_int: return LibcValue::makeInt(v.i);
	case cexpr_uint: return LibcValue::makeUInt(v.u);
	case cexpr_real: return LibcValue::makeReal(v.r);
	case cexpr_bool: return LibcValue::makeBool(v.b);
	case cexpr_string: return LibcValue::makeString(v.s);
	case cexpr_bytes: return LibcValue::makeBytes(v.bytes);
	case cexpr_handle: return LibcValue::makeHandle(v.i);
	default: return LibcValue();
	}
}

static Cexpr_value from_libc(const LibcValue &v)
{
	switch (v.type)
	{
	case libc_int: return Cexpr_value::makeInt(v.i);
	case libc_uint: return Cexpr_value::makeUInt(v.u);
	case libc_real: return Cexpr_value::makeReal(v.r);
	case libc_bool: return Cexpr_value::makeBool(v.i != 0);
	case libc_string: return Cexpr_value::makeString(v.s);
	case libc_bytes: return Cexpr_value::makeBytes(v.b);
	case libc_handle: return Cexpr_value::makeHandle(v.i);
	default: return Cexpr_value();
	}
}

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
	//R11: expose compiled runtime functions (built-ins + registered modules)
	//through the same typed registry used by call/exec/describe/resolve.
	this->functions_.import(ClibcFunctionHub::global());
	this->functions_.attach(&this->registry);
}

Clibc::~Clibc()
{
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
	LibcResult lr;

	for (size_t i = 0; i < args.size(); ++i) values.push_back(to_libc(args[i]));
	int rc = this->registry.invoke(alias.c_str(), values, lr);
	result.status = lr.status;
	result.err = lr.err;
	result.output = lr.output;
	result.value = from_libc(lr.value);
	result.outputs.clear();
	for (size_t i = 0; i < lr.outputs.size(); ++i) result.outputs.push_back(from_libc(lr.outputs[i]));
	return rc;
}
