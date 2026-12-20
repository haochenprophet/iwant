#ifndef K__SYNCHRONIZED_H
#define K__SYNCHRONIZED_H

#include "keyword.h"

namespace n_k__synchronized {
	class CK_synchronized :public n_keyword::Ckeyword
	{
	public:
		CK_synchronized();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__synchronized;

#endif
