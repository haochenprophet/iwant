#ifndef K_NO_H
#define K_NO_H

#include "keyword.h"

namespace n_k_no {
	class CKno :public n_keyword::Ckeyword
	{
	public:
		CKno();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_no;

#endif
