#ifndef K__SYNTHESIZE_H
#define K__SYNTHESIZE_H

#include "keyword.h"

namespace n_k__synthesize {
	class CK_synthesize :public n_keyword::Ckeyword
	{
	public:
		CK_synthesize();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__synthesize;

#endif
