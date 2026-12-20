#ifndef K__AVAILABLE_H
#define K__AVAILABLE_H

#include "keyword.h"

namespace n_k__available {
	class CK_available :public n_keyword::Ckeyword
	{
	public:
		CK_available();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__available;

#endif
