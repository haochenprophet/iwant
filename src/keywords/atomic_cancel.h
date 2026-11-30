#ifndef ATOMIC_CANCEL_H
#define ATOMIC_CANCEL_H

#include "keyword.h"

namespace n_atomic_cancel {
	class Catomic_cancel :public n_keyword::Ckeyword
	{
	public:
		Catomic_cancel();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_atomic_cancel;

#endif
