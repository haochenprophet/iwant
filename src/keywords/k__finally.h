#ifndef K__FINALLY_H
#define K__FINALLY_H

#include "keyword.h"

namespace n_k__finally {
	class CK_finally :public n_keyword::Ckeyword
	{
	public:
		CK_finally();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__finally;

#endif
