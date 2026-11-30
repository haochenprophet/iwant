#ifndef THREAD_H
#define THREAD_H

#include "keyword.h"

namespace n_thread {
	class Cthread :public n_keyword::Ckeyword
	{
	public:
		Cthread();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_thread;

#endif
