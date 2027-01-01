//Verifies Cmath::add_global_objects forwards to math_add_objects and stays
//idempotent.  The fake loader below avoids linking the non-libc crypto/utility
//wrappers (crc/md5/rsa/sha/sum) which depend on the file package.
#include "math/_math.h"
#include <iostream>

static int g_added = 0;

void math_add_objects(Object *p)
{
	if (p != nullptr) p->addMe(p);
	++g_added;
}

int main()
{
	Cmath pkg;
	Object home;
	pkg.add_global_objects(&home);
	size_t once = home.family.size();
	pkg.add_global_objects(&home);
	bool ok = (g_added == 2 && once == 1 && home.family.size() == once);
	std::cout << "CMATH_LOADER " << (ok ? "pass=1 fail=0" : "pass=0 fail=1") << "\n";
	return ok ? 0 : 1;
}
