#ifndef CODE_DEBUG_H
#define CODE_DEBUG_H

#include "code_gen.h"
#include "code_semantic.h"
#include "code_verify.h"
#include <string>
#include <vector>

namespace n_code_debug {

	//CcodeDebug: run pipeline stages with per-stage status/timing; optional trace file.
	class CcodeDebug : public Object
	{
	public:
		std::vector<std::string> trace;
		std::string trace_path;
		int stages;
		int failed_stage;
	public:
		CcodeDebug();
		~CcodeDebug();
		int my_init(void *p = nullptr);
		int debug_file(char *source, char *target, char *trace_out);
		int add(const char *stage, bool ok, long long ms, const std::string &detail);
		int flush_trace();
		size_t my_size() { return sizeof(CcodeDebug); }
	private:
		int failed_at(const char *stage);
	};
}

using namespace n_code_debug;

#endif
