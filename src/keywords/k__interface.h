#ifndef K__INTERFACE_H
#define K__INTERFACE_H

#include "keyword.h"

namespace n_k__interface {
	class CK_interface :public n_keyword::Ckeyword
	{
	public:
		CK_interface();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__interface;

#endif
