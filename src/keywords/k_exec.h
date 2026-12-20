#ifndef K_EXEC_H
#define K_EXEC_H

#include "keyword.h"

namespace n_k_exec {
	class CKexec :public n_keyword::Ckeyword
	{
	public:
		CKexec();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_exec;

#endif
