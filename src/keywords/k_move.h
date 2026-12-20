#ifndef K_MOVE_H
#define K_MOVE_H

#include "keyword.h"

namespace n_k_move {
	class CKmove :public n_keyword::Ckeyword
	{
	public:
		CKmove();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_move;

#endif
