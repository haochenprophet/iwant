#ifndef K_EXIT_H
#define K_EXIT_H

#include "keyword.h"

namespace n_k_exit {
	class CKexit :public n_keyword::Ckeyword
	{
	public:
		CKexit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_exit;

#endif
