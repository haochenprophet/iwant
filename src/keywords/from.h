#ifndef FROM_H
#define FROM_H

#include "keyword.h"

namespace n_from {
	class Cfrom :public n_keyword::Ckeyword
	{
	public:
		Cfrom();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_from;

#endif
