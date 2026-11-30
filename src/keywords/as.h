#ifndef AS_H
#define AS_H

#include "keyword.h"

namespace n_as {
	class Cas :public n_keyword::Ckeyword
	{
	public:
		Cas();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_as;

#endif
