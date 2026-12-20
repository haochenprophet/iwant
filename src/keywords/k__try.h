#ifndef K__TRY_H
#define K__TRY_H

#include "keyword.h"

namespace n_k__try {
	class CK_try :public n_keyword::Ckeyword
	{
	public:
		CK_try();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__try;

#endif
