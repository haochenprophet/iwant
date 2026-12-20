#ifndef KEYWORDS_OR_H
#define KEYWORDS_OR_H

#include "keyword.h"

namespace n_or {
	class Cor :public n_keyword::Ckeyword
	{
	public:
		Cor();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_or;

#endif
