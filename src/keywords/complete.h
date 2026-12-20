#ifndef COMPLETE_H
#define COMPLETE_H

#include "keyword.h"

namespace n_complete {
	class Ccomplete :public n_keyword::Ckeyword
	{
	public:
		Ccomplete();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_complete;

#endif
