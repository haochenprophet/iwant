// ai/object-factory/miniworld_stub.cpp
// Round 017: minimal implementations so object.cpp can link without libuuid,
// CoCreateGuid, or the ex_func package.
#include "object/object.h"
#include "uuid/uuid.h"

static unsigned long g_uuid_seq = 0;

Ouuid::Ouuid()
{
	g_uuid_seq++;
	char buf[64];
	snprintf(buf, sizeof(buf), "000000000000000000000000%08lX", g_uuid_seq);
	this->uuid = buf;
}

Ouuid::~Ouuid()
{
}

int Ouuid::create_uuid(std::string & uuid_s, char * format)
{
	(void)format;
	g_uuid_seq++;
	char buf[64];
	snprintf(buf, sizeof(buf), "000000000000000000000000%08lX", g_uuid_seq);
	uuid_s = buf;
	return 0;
}

int Ouuid::create(char * format)
{
	return this->create_uuid(this->uuid, format);
}

int runcmd(void *cmd)
{
	(void)cmd;
	return 0;//test stub: no system()
}

// Round 017: Udata has a virtual runme (key function in data.cpp).
// Providing it here emits the vtable so object.cpp can link without src/data.
#include "data/data.h"
namespace n_data {
	int Udata::runme(void *myname, Udata *p)
	{
		(void)myname;
		(void)p;
		return 0;
	}
}
