#ifndef KEYWORDS_LOOP_H
#define KEYWORDS_LOOP_H

#include "keyword.h"

namespace n_loop {
	class Cloop :public n_keyword::Ckeyword
	{
	public:
		Cloop();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_loop;

#endif
