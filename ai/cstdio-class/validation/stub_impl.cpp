// Implementations for the minimal Object stub.  Behavior mirrors src/object
// closely enough for dispatch/exit-code tests; it is not a general Object.
#include "object/object.h"

Object::Object()
{
	this->name = "Object";
	this->alias = "object";
	this->silent = 0;
	this->error = 0;
	this->main_return_value = -1;
	this->action = 0;
	this->before = nullptr;
	this->after = nullptr;
	this->range_start.ull = 0;
	this->range_amount.ull = 0;
}

Object::~Object()
{
}

int Object::my_init(void *p)
{
	return 0;
}

size_t Object::my_size()
{
	return sizeof(Object);
}

int Object::func(void *p)
{
	return 0;
}

int Object::get(void *p)
{
	return 0;
}

int Object::set_action_parameter(int argc, char* argv[])
{
	return 0;
}

int Object::do_action(void *a)
{
	return 0;
}

int Object::deal_cmd(int argc, char *argv[])
{
	return -1;
}

int Object::set_main_ret(int ret)
{
	this->main_return_value = ret;
	return ret;
}

static int net_action_end(Action *a)
{
	return (a->t == 0 && a->action_class == 0 && a->name == nullptr) ? 1 : 0;
}

int Object::action_help(Action *a, int count)
{
	int i;

	printf("[action]:\n");
	for (i = 0; i < count; i++)
	{
		if (net_action_end(&a[i])) break;
		if (a[i].name) printf("%d %s", (int)a[i].t, a[i].name);
		if (a[i].help) printf(" :%s", a[i].help);
		printf("\n");
	}
	return 0;
}

ACTION_T Object::get_action(Action *a, int count, char *name)
{
	int i;

	for (i = 0; i < count; i++)
	{
		if (net_action_end(&a[i])) break;
		if (a[i].name && name && 0 == strcmp(a[i].name, name)) return a[i].t;
	}
	return (ACTION_T)0;
}

int Object::get_cmd(int argc, char *argv[], char *cmd)
{
	while (argc > 0)
	{
		argc--;
		if (argv[argc] && cmd && 0 == strcmp(argv[argc], cmd)) return argc;
	}
	return -1;
}

int Object::execute(void *p)
{
	return 0;
}

int Object::display(void *p)
{
	return 0;
}

int Object::allot(int size, void **o_addr)
{
	if (o_addr == nullptr || size <= 0) return 0;
	*o_addr = new char[(size_t)size];
	return size;
}

int Object::delete_allot(void **addr)
{
	if (addr != nullptr && *addr != nullptr)
	{
		delete[] (char *)(*addr);
		*addr = nullptr;
	}
	return 0;
}

wstring Object::s_ws(string *sp)
{
	wstring out;

	if (sp == nullptr) return out;
	out.assign(sp->begin(), sp->end());
	return out;
}

string Object::ws_s(wstring *ws)
{
	string out;

	if (ws == nullptr) return out;
	out.assign(ws->begin(), ws->end());
	return out;
}

wstring Object::wc_s(wchar_t *wc)
{
	return wstring(wc ? wc : L"");
}

// cstdio package registration hooks (minimal family bookkeeping).
void Object::addMe(Object *o)
{
	if (o == nullptr) o = this;
	void *key = static_cast<void *>(o);
	for (std::list<void *>::const_iterator it = this->family.begin(); it != this->family.end(); ++it)
	{
		if (*it == key) return;
	}
	this->family.push_back(key);
}

Object * Object::where()
{
	return this;
}
