#ifndef _THREAD_LOCAL_H
#define _THREAD_LOCAL_H

#include "keyword.h"

namespace n__Thread_local {
	class C_Thread_local :public n_keyword::Ckeyword
	{
	public:
		C_Thread_local();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Thread_local;

#endif
