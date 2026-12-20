#ifndef RESTRICT_H
#define RESTRICT_H

#include "keyword.h"

namespace n_restrict {
	class Crestrict :public n_keyword::Ckeyword
	{
	public:
		Crestrict();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_restrict;

#endif
