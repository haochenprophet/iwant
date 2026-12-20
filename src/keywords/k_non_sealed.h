#ifndef K_NON_SEALED_H
#define K_NON_SEALED_H

#include "keyword.h"

namespace n_k_non_sealed {
	class CKnon_sealed :public n_keyword::Ckeyword
	{
	public:
		CKnon_sealed();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_non_sealed;

#endif
