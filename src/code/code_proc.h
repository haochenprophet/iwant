#ifndef CODE_PROC_H
#define CODE_PROC_H

#include "object/object.h"
#include <string>

namespace n_code_proc {

	//CcodeProc: run an external command without a shell (no system()/popen()).
	//stdout+stderr are redirected to out_file; timeout kills the child.
	class CcodeProc : public Object
	{
	public:
		CcodeProc();
		~CcodeProc();
		int my_init(void *p = nullptr);
		static int run(char *cmd, char *out_file, int timeout_ms, int *exit_code, int *timed_out);
		size_t my_size() { return sizeof(CcodeProc); }
	};
}

using namespace n_code_proc;

#endif
