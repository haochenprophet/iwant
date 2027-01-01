#ifndef LIBC_FORMAT_H
#define LIBC_FORMAT_H

#include "libc_registry.h"

#include <cstddef>
#include <string>
#include <vector>

namespace n_libc {

	struct ClibcFormatOptions
	{
		bool allow_percent_n;//default false: %n is rejected (security)
		std::vector<long long> *percent_n_counts;//receives counts when allowed
		size_t max_output;//hard output budget (default 16 MiB)
		size_t max_field;//max width/precision (default 1 MiB)

		ClibcFormatOptions() :allow_percent_n(false), percent_n_counts(nullptr),
			max_output(16u * 1024u * 1024u), max_field(1024u * 1024u) {}
	};

	//Typed printf engine.  Formats LibcValue arguments without C varargs, so it
	//is safe to use from the interpreter and from checked thunks.  Supports
	//flags -+ #0', width/precision (literal and *), POSIX positional N$, length
	//hh h l ll j z t L and conversions d i u o x X f F e E g G a A c s p %.
	//%n is rejected unless allow_percent_n is set (then counts are recorded in
	//percent_n_counts without consuming an argument).
	class ClibcFormat
	{
	public:
		//Returns output length (>=0) or -1 with *err_out set.  Output is complete
		//(never silently truncated); exceeding max_output fails with EOVERFLOW.
		static int format(const std::string &fmt, const std::vector<LibcValue> &args,
			std::string &out, int *err_out = nullptr,
			const ClibcFormatOptions &options = ClibcFormatOptions());
	};

}

using namespace n_libc;

#endif
