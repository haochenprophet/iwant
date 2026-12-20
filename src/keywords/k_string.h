#ifndef K_STRING_H
#define K_STRING_H

#include "keyword.h"

namespace n_k_string {
	class CKstring :public n_keyword::Ckeyword
	{
	public:
		CKstring();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_string;

#endif
