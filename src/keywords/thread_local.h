#ifndef THREAD_LOCAL_H
#define THREAD_LOCAL_H

#include "keyword.h"

namespace n_thread_local {
	class Cthread_local :public n_keyword::Ckeyword
	{
	public:
		Cthread_local();
		int my_init(void *p=nullptr);
	};
}

using namespace n_thread_local;

#endif
