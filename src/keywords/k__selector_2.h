#ifndef K__SELECTOR_2_H
#define K__SELECTOR_2_H

#include "keyword.h"

namespace n_k__selector_2 {
	class CK__selector :public n_keyword::Ckeyword
	{
	public:
		CK__selector();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__selector_2;

#endif
