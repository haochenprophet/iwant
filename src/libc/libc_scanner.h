#ifndef LIBC_SCANNER_H
#define LIBC_SCANNER_H

#include "libc_registry.h"

#include <cstddef>
#include <string>
#include <vector>

namespace n_libc {

	enum ClibcScanMode
	{
		libc_scan_code = 0,//identifiers outside comments/strings; call flag from following '('
		libc_scan_raw = 1,//identifiers everywhere, including comments/strings
		libc_scan_strings = 2//aliases inside double-quoted string literals, longest match
	};

	struct ClibcScannerOptions
	{
		ClibcScanMode mode;
		bool require_call;//code/raw: keep only identifiers followed by '('
		bool include_descriptors;//include aliases that only have descriptor signatures
		size_t max_matches;

		ClibcScannerOptions() :mode(libc_scan_code), require_call(false),
			include_descriptors(true), max_matches(4096) {}
	};

	struct ClibcScanMatch
	{
		std::string alias;
		size_t offset;//byte offset in input
		size_t length;//alias length in bytes
		size_t line;//1-based
		size_t column;//1-based byte column
		bool call;//followed by '(' (code/raw), false for string content
		bool callable;//at least one bound signature
		std::vector<std::string> headers;
		std::vector<std::string> packages;
	};

	//Symbol scanner over the libc catalog.  Code/raw modes tokenize C
	//identifiers (no false hits like "abs" inside "fabs"); strings mode finds
	//the longest alias at identifier boundaries inside string literals.
	class ClibcScanner
	{
	public:
		static std::vector<ClibcScanMatch> scan(const std::string &text,
			const ClibcRegistry &registry, const ClibcScannerOptions &options = ClibcScannerOptions());
		static std::string to_text(const std::vector<ClibcScanMatch> &matches);
		static std::string to_json(const std::vector<ClibcScanMatch> &matches);
	};

}

using namespace n_libc;

#endif
