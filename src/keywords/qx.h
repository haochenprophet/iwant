#ifndef QX_H
#define QX_H

#include "keyword.h"

namespace n_qx {
	class Cqx :public n_keyword::Ckeyword
	{
	public:
		Cqx();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_qx;

#endif
