#ifndef K__SELECTOR_H
#define K__SELECTOR_H

#include "keyword.h"

namespace n_k__selector {
	class CK_selector :public n_keyword::Ckeyword
	{
	public:
		CK_selector();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__selector;

#endif
