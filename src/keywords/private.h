#ifndef PRIVATE_H
#define PRIVATE_H

#include "keyword.h"

namespace n_private {
	class Cprivate :public n_keyword::Ckeyword
	{
	public:
		Cprivate();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_private;

#endif
