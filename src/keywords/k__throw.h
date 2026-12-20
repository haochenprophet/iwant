#ifndef K__THROW_H
#define K__THROW_H

#include "keyword.h"

namespace n_k__throw {
	class CK_throw :public n_keyword::Ckeyword
	{
	public:
		CK_throw();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__throw;

#endif
