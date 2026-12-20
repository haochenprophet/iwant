#ifndef LEFT_H
#define LEFT_H

#include "keyword.h"

namespace n_left {
	class Cleft :public n_keyword::Ckeyword
	{
	public:
		Cleft();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_left;

#endif
