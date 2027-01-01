#ifndef LIBC_SCAN_H
#define LIBC_SCAN_H

#include "libc_registry.h"

#include <cstddef>
#include <string>
#include <vector>

namespace n_libc {

	struct ClibcScanOptions
	{
		size_t max_string;//default width for %s / %[...] (default 4096)
		size_t max_width;//maximum explicit field width (default 1 MiB)

		ClibcScanOptions() :max_string(4096), max_width(1024u * 1024u) {}
	};

	//Interpretation-level scanf result: typed values instead of raw pointers.
	//C-style scanf/sscanf remain direct C++ wrappers; this API is the safe
	//value-model counterpart used by the interpreter/CLI.
	struct ClibcScanResult
	{
		int assigned;//number of non-suppressed input conversions
		bool eof;//input ended/failed before input could be read
		bool matched;//true if the scan reached a clean or input-failure end
		size_t consumed;//characters consumed from input
		std::vector<LibcValue> values;//assigned conversion values, in order
		std::vector<long long> counts;//%n counts, in order of appearance

		ClibcScanResult() :assigned(0), eof(false), matched(false), consumed(0) {}
	};

	//Typed scanf engine.  Supports whitespace/literal matching, %* suppression,
	//width, length hh h l ll j z t L, conversions d i u o x X f e E g G a A c s
	//[...] n p and %%.
	class ClibcScan
	{
	public:
		//Returns assigned count (>=0), or -1 on invalid format/argument with
		//*err_out set.  eof indicates input failure (C sscanf returns EOF when
		//assigned==0 and eof is set).
		static int scan(const std::string &input, const std::string &format,
			ClibcScanResult &result, int *err_out = nullptr,
			const ClibcScanOptions &options = ClibcScanOptions());
	};

}

using namespace n_libc;

#endif
