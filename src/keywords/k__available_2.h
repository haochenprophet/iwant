#ifndef K__AVAILABLE_2_H
#define K__AVAILABLE_2_H

#include "keyword.h"

namespace n_k__available_2 {
	class CK__available :public n_keyword::Ckeyword
	{
	public:
		CK__available();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__available_2;

#endif
