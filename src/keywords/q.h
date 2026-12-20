#ifndef Q_H
#define Q_H

#include "keyword.h"

namespace n_q {
	class Cq :public n_keyword::Ckeyword
	{
	public:
		Cq();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_q;

#endif
