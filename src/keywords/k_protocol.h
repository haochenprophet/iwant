#ifndef K_PROTOCOL_H
#define K_PROTOCOL_H

#include "keyword.h"

namespace n_k_protocol {
	class CKprotocol :public n_keyword::Ckeyword
	{
	public:
		CKprotocol();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_protocol;

#endif
