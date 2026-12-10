#include "libc/libc_all_h_include.h"
#include <cmath>
#include <cstring>
#include <iostream>

static int checks = 0;
static int fails = 0;

static void check(const char *name, bool ok)
{
	++checks;
	if (ok)
	{
		std::cout << "PASS  " << name << "\n";
	}
	else
	{
		++fails;
		std::cout << "FAIL  " << name << "\n";
	}
}

int main()
{
	ClibcRegistry reg;
	LibcResult r;

	{
		std::vector<LibcValue> args;
		args.push_back(LibcValue::makeString("hello"));
		int rc = reg.invoke("strlen", args, r);
		check("strlen returns length", rc == 0 && r.status == 0 && r.value.type == libc_uint && r.value.u == 5 && r.err == 0);
	}

	{
		std::vector<LibcValue> args;
		args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(8, 0)));
		args.push_back(LibcValue::makeString("abc"));
		args.push_back(LibcValue::makeInt(3));
		int rc = reg.invoke("memcpy", args, r);
		check("memcpy copies bytes", rc == 0 && r.value.type == libc_bytes && r.value.b.size() == 3 &&
			r.value.b[0] == 'a' && r.value.b[1] == 'b' && r.value.b[2] == 'c');
	}

	{
		std::vector<LibcValue> args;
		args.push_back(LibcValue::makeString("x=%d s=%s\n"));
		args.push_back(LibcValue::makeInt(42));
		args.push_back(LibcValue::makeString("hi"));
		int rc = reg.invoke("printf", args, r);
		check("printf variadic formatting", rc == 0 && r.status == 0 && r.output == "x=42 s=hi\n" &&
			r.value.type == libc_int && r.value.i == 10);
	}

	{
		std::vector<LibcValue> args;
		args.push_back(LibcValue::makeInt(-7));
		int rc = reg.invoke("abs", args, r);
		check("abs int overload", rc == 0 && r.value.type == libc_int && r.value.i == 7);
	}
	{
		std::vector<LibcValue> args;
		args.push_back(LibcValue::makeReal(-2.5));
		int rc = reg.invoke("abs", args, r);
		check("abs real overload", rc == 0 && r.value.type == libc_real && std::fabs((double)r.value.r - 2.5) < 1e-9);
	}

	{
		std::vector<LibcValue> args;
		args.push_back(LibcValue::makeString("x"));
		LibcResult bad;
		int rc = reg.invoke("no_such_function", args, bad);
		check("unknown alias rejected", rc == -1 && reg.find("no_such_function", args) == nullptr);
	}

	std::cout << "LIBC pass=" << (checks - fails) << " fail=" << fails << "\n";
	return fails == 0 ? 0 : 1;
}
