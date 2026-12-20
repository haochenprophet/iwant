#ifndef K_SOURCE_H
#define K_SOURCE_H

#include "keyword.h"

namespace n_k_source {
	class CKsource :public n_keyword::Ckeyword
	{
	public:
		CKsource();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_source;

#endif
