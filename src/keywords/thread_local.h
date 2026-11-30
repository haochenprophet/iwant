#ifndef THREAD_LOCAL_H
#define THREAD_LOCAL_H

#include "keyword.h"

namespace n_thread_local {
	class Cthread_local :public n_keyword::Ckeyword
	{
	public:
		Cthread_local();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_thread_local;

#endif
