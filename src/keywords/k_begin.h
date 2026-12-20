#ifndef K_BEGIN_H
#define K_BEGIN_H

#include "keyword.h"

namespace n_k_begin {
	class CKbegin :public n_keyword::Ckeyword
	{
	public:
		CKbegin();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_begin;

#endif
