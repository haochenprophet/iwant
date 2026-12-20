#ifndef K_DATA_H
#define K_DATA_H

#include "keyword.h"

namespace n_k_data {
	class CKdata :public n_keyword::Ckeyword
	{
	public:
		CKdata();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_data;

#endif
