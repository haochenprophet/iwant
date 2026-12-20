#ifndef QR_H
#define QR_H

#include "keyword.h"

namespace n_qr {
	class Cqr :public n_keyword::Ckeyword
	{
	public:
		Cqr();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_qr;

#endif
