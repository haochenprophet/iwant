#ifndef MATCH_H
#define MATCH_H

#include "keyword.h"

namespace n_match {
	class Cmatch :public n_keyword::Ckeyword
	{
	public:
		Cmatch();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_match;

#endif
