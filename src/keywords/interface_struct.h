#ifndef INTERFACE_STRUCT_H
#define INTERFACE_STRUCT_H

#include "keyword.h"

namespace n_interface_struct {
	class Cinterface_struct :public n_keyword::Ckeyword
	{
	public:
		Cinterface_struct();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_interface_struct;

#endif
