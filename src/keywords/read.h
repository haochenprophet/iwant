#ifndef READ_H
#define READ_H

#include "keyword.h"

namespace n_read {
	class Cread :public n_keyword::Ckeyword
	{
	public:
		Cread();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_read;

#endif
