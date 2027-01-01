#include "libc_bindings.h"

namespace n_libc {

//Generated wrapper bindings are added in R3 by
//ai/libc-class/tools/gen_libc_registry.py.  The function exists from R2 so
//the registration order (native core first, generated wrappers second) is
//stable.
void libc_register_auto(ClibcRegistry &reg)
{
	(void)reg;
}

}
