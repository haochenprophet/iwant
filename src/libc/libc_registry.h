#ifndef LIBC_REGISTRY_H
#define LIBC_REGISTRY_H

#include <string>
#include <vector>

namespace n_libc {

	enum LibcType
	{
		libc_void = 0,
		libc_int,
		libc_uint,
		libc_real,
		libc_string,
		libc_bytes
	};

	struct LibcValue
	{
		LibcType type;
		long long i;
		unsigned long long u;
		long double r;
		std::string s;
		std::vector<unsigned char> b;

		LibcValue() :type(libc_void), i(0), u(0), r(0) {}

		static LibcValue makeInt(long long v)
		{
			LibcValue x; x.type = libc_int; x.i = v; return x;
		}
		static LibcValue makeUInt(unsigned long long v)
		{
			LibcValue x; x.type = libc_uint; x.u = v; return x;
		}
		static LibcValue makeReal(long double v)
		{
			LibcValue x; x.type = libc_real; x.r = v; return x;
		}
		static LibcValue makeString(const std::string &v)
		{
			LibcValue x; x.type = libc_string; x.s = v; return x;
		}
		static LibcValue makeBytes(const std::vector<unsigned char> &v)
		{
			LibcValue x; x.type = libc_bytes; x.b = v; return x;
		}
	};

	struct LibcResult
	{
		int status;
		int err;
		LibcValue value;
		std::string output;
		LibcResult() :status(-1), err(0) {}
	};

	typedef int (*LibcThunk)(const std::vector<LibcValue> &, LibcResult &);

	struct LibcSignature
	{
		const char *alias;
		const char *header;
		int argc;
		bool variadic;
		LibcType arg0_type;
		bool typed_arg0;
		LibcThunk thunk;
	};

	class ClibcRegistry
	{
	public:
		ClibcRegistry();
		void add(const LibcSignature &sig);
		const LibcSignature *find(const char *alias, const std::vector<LibcValue> &args) const;
		int invoke(const char *alias, const std::vector<LibcValue> &args, LibcResult &result) const;
		size_t size() const { return this->sigs.size(); }

	private:
		std::vector<LibcSignature> sigs;
	};

}

using namespace n_libc;

#endif
