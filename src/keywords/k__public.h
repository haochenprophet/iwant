#ifndef K__PUBLIC_H
#define K__PUBLIC_H

#include "keyword.h"

namespace n_k__public {
	class CK_public :public n_keyword::Ckeyword
	{
	public:
		CK_public();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__public;

#endif
