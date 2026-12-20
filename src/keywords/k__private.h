#ifndef K__PRIVATE_H
#define K__PRIVATE_H

#include "keyword.h"

namespace n_k__private {
	class CK_private :public n_keyword::Ckeyword
	{
	public:
		CK_private();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__private;

#endif
