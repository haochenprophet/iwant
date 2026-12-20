#ifndef K__PROTOCOL_H
#define K__PROTOCOL_H

#include "keyword.h"

namespace n_k__protocol {
	class CK_protocol :public n_keyword::Ckeyword
	{
	public:
		CK_protocol();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__protocol;

#endif
