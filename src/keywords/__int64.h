#ifndef __INT64_H
#define __INT64_H

#include "keyword.h"

namespace n___int64 {
	class C__int64 :public n_keyword::Ckeyword
	{
	public:
		C__int64();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___int64;

#endif
