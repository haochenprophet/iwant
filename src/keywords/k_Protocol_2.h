#ifndef K_PROTOCOL_2_H
#define K_PROTOCOL_2_H

#include "keyword.h"

namespace n_k_Protocol_2 {
	class CKProtocol :public n_keyword::Ckeyword
	{
	public:
		CKProtocol();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_Protocol_2;

#endif
