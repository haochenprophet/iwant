#ifndef K__ENCODE_H
#define K__ENCODE_H

#include "keyword.h"

namespace n_k__encode {
	class CK_encode :public n_keyword::Ckeyword
	{
	public:
		CK_encode();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__encode;

#endif
